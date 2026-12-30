#include "SqliteSearchIndex.h"

#include "FileNoteStore.h"

#include <QCoreApplication>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include <algorithm>
#include <utility>

namespace p3 {
namespace {

StorageStatus makeStatus(StorageError code, const QString& message = QString())
{
    StorageStatus status;
    status.code = code;
    status.message = message;
    return status;
}

QString sqlFailure(const QSqlQuery& query, const QString& context)
{
    return QStringLiteral("%1失败：%2").arg(context, query.lastError().text());
}

// 把用户输入包成 FTS5 短语，并转义内部双引号。
// 这样 % _ " : 以及 NEAR/OR 等关键字都只会被当成要匹配的文字，不会被解析成查询语法。
QString asFtsPhrase(const QString& text)
{
    QString phrase = QStringLiteral("\"");
    for (const QChar& ch : text) {
        phrase += (ch == QLatin1Char('"')) ? QLatin1String("\"\"") : QString(ch);
    }
    phrase += QLatin1Char('"');
    return phrase;
}

// 实测：trigram 分词最短需要 3 个字符，少于 3 个字符时 FTS 路径必然空手，跳过省一次查询。
constexpr int kTrigramMinChars = 3;
// 摘要在命中位置前后各取的上下文字符数。
constexpr int kSnippetRadius = 30;
// 只有标题命中时，摘要取首行的长度上限。
constexpr int kSnippetFallbackChars = 80;

} // namespace

SqliteSearchIndex::SqliteSearchIndex()
{
    static int counter = 0;
    ++counter;
    // 每个实例独占一个连接名，避免多个索引实例互相干扰，也避免与 A 主程序的连接重名。
    connectionName_ = QStringLiteral("p3-search-%1-%2")
                          .arg(counter)
                          .arg(static_cast<qint64>(QCoreApplication::applicationPid()));
}

SqliteSearchIndex::~SqliteSearchIndex()
{
    if (QSqlDatabase::contains(connectionName_)) {
        {
            // 先在局部作用域里销毁 QSqlDatabase 对象，再移除连接，否则 Qt 会告警。
            QSqlDatabase db = QSqlDatabase::database(connectionName_, /*open=*/false);
            if (db.isOpen()) {
                db.close();
            }
        }
        QSqlDatabase::removeDatabase(connectionName_);
    }
}

QString SqliteSearchIndex::engineReport()
{
    const bool hasSqlite = QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"));
    QString report = QStringLiteral("QSQLITE 可用: %1 | 驱动: %2")
                         .arg(hasSqlite ? QStringLiteral("是") : QStringLiteral("否"),
                              QSqlDatabase::drivers().join(QStringLiteral(", ")));
    if (!hasSqlite) {
        return report;
    }

    const QString name = QStringLiteral("p3-search-engine-report");
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name);
        db.setDatabaseName(QStringLiteral(":memory:"));
        if (!db.open()) {
            report += QStringLiteral(" | 打开内存库失败: %1").arg(db.lastError().text());
        } else {
            QSqlQuery version(db);
            if (version.exec(QStringLiteral("select sqlite_version()")) && version.next()) {
                report += QStringLiteral(" | SQLite %1").arg(version.value(0).toString());
            }
            QSqlQuery fts(db);
            report += fts.exec(QStringLiteral("create virtual table probe_fts using fts5(b)"))
                          ? QStringLiteral(" | FTS5 可用")
                          : QStringLiteral(" | FTS5 不可用(%1)").arg(fts.lastError().text());
            QSqlQuery trigram(db);
            report += trigram.exec(QStringLiteral(
                        "create virtual table probe_tri using fts5(b, tokenize='trigram case_sensitive 0')"))
                          ? QStringLiteral(" | trigram 可用")
                          : QStringLiteral(" | trigram 不可用(%1)").arg(trigram.lastError().text());
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(name);
    return report;
}

QString SqliteSearchIndex::modeDescription() const
{
    if (ftsReady_) {
        return QStringLiteral("双路检索：FTS5 + trigram 影子索引已建立并参与补充召回，"
                              "标题与正文另做 instr() 字面子串扫描，补足 2 字中文词");
    }
    return QStringLiteral("降级模式：FTS5/trigram 不可用，仅 instr() 字面子串扫描生效");
}

StorageStatus SqliteSearchIndex::ensureOpen()
{
    if (opened_) {
        return makeStatus(StorageError::None);
    }
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        return makeStatus(
            StorageError::WriteFailed,
            QStringLiteral("SQLite 驱动不可用，无法建立全文索引。%1").arg(engineReport()));
    }

    const auto initializeDatabase = [this]() -> StorageStatus {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName_);
        db.setDatabaseName(QStringLiteral(":memory:"));
        if (!db.open()) {
            return makeStatus(StorageError::WriteFailed,
                              QStringLiteral("打开内存索引库失败：%1").arg(db.lastError().text()));
        }

        QSqlQuery create(db);
        if (!create.exec(QStringLiteral(
                "create table note ("
                "rowid integer primary key, "
                "id text not null, "
                "folded_id text not null unique, "
                "title text not null, "
                "title_folded text not null, "
                "body text not null, "
                "body_folded text not null)"))) {
            return makeStatus(StorageError::WriteFailed,
                              QStringLiteral("建立索引表失败：%1").arg(create.lastError().text()));
        }
        return {};
    };
    const auto status = initializeDatabase();
    if (!status.ok()) {
        QSqlDatabase::removeDatabase(connectionName_);
        return status;
    }

    opened_ = true;
    ftsReady_ = recreateFtsTable();
    return makeStatus(StorageError::None);
}

bool SqliteSearchIndex::recreateFtsTable()
{
    QSqlDatabase db = QSqlDatabase::database(connectionName_);
    {
        QSqlQuery drop(db);
        drop.exec(QStringLiteral("drop table if exists note_fts"));
    }
    QSqlQuery create(db);
    if (!create.exec(QStringLiteral(
            "create virtual table note_fts using fts5("
            "title, body, content='note', content_rowid='rowid', "
            "tokenize='trigram case_sensitive 0')"))) {
        return false;
    }
    // 外部内容表必须 rebuild 一次，才能把 note 表已有内容灌进倒排索引。
    QSqlQuery rebuild(db);
    if (!rebuild.exec(QStringLiteral("insert into note_fts(note_fts) values('rebuild')"))) {
        return false;
    }
    // 校验影子索引行数与内容表一致，防止 FTS 索引与 note 表脱节后仍被当作可用。
    QSqlQuery count(db);
    if (count.exec(QStringLiteral("select (select count(*) from note), (select count(*) from note_fts)"))
        && count.next()) {
        if (count.value(0).toInt() != count.value(1).toInt()) {
            QSqlQuery drop(db);
            drop.exec(QStringLiteral("drop table if exists note_fts"));
            return false;
        }
    }
    return true;
}

StorageStatus SqliteSearchIndex::rebuild(const QList<Note>& notes)
{
    const StorageStatus opened = ensureOpen();
    if (!opened.ok()) {
        return opened;
    }

    // 先在内存里校验，避免带着非法输入进事务。
    QStringList foldedIds;
    foldedIds.reserve(notes.size());
    for (int i = 0; i < notes.size(); ++i) {
        const Note& note = notes.at(i);
        const StorageStatus idCheck = FileNoteStore::checkNoteId(note.id);
        if (!idCheck.ok()) {
            return makeStatus(
                StorageError::InvalidNoteId,
                QStringLiteral("快照第 %1 条笔记编号非法（%2）。索引未重建，仍保留上一次结果。")
                    .arg(i + 1)
                    .arg(note.id.isEmpty() ? QStringLiteral("空") : note.id));
        }
        foldedIds.append(note.id.toCaseFolded());
    }
    const StorageStatus conflict = FileNoteStore::checkCaseFoldConflict(foldedIds);
    if (!conflict.ok()) {
        return makeStatus(conflict.code,
                          QStringLiteral("%1 索引未重建，仍保留上一次结果。").arg(conflict.message));
    }

    QSqlDatabase db = QSqlDatabase::database(connectionName_);
    // 全量重建包在事务里：任一步失败整体回滚，A 拿到的仍是上一份可用索引。
    if (!db.transaction()) {
        return makeStatus(StorageError::WriteFailed,
                          QStringLiteral("开始索引事务失败：%1").arg(db.lastError().text()));
    }

    const auto fail = [&db](const StorageStatus& status) {
        db.rollback(); // 回滚后 note 表保持旧内容，上一次索引依旧可用。
        return status;
    };

    {
        // 先删影子索引，避免替换内容期间出现「旧索引配新内容」的错配。
        QSqlQuery drop(db);
        if (ftsReady_ && !drop.exec(QStringLiteral("drop table if exists note_fts"))) {
            return fail(makeStatus(StorageError::WriteFailed, sqlFailure(drop, QStringLiteral("清理旧索引 "))));
        }
        QSqlQuery clear(db);
        if (!clear.exec(QStringLiteral("delete from note"))) {
            return fail(makeStatus(StorageError::WriteFailed, sqlFailure(clear, QStringLiteral("清空笔记表 "))));
        }
    }

    QSqlQuery insert(db);
    // coalesce 是必需的：A 交来的笔记可能正文为空（只有标题行的 .md）。
    // Qt 会把空 QString 当 NULL 绑定，直接写会撞上下面的 not null 约束，让整批重建失败回滚。
    insert.prepare(QStringLiteral(
        "insert into note(rowid, id, folded_id, title, title_folded, body, body_folded) "
        "values(?1, coalesce(?2, ''), coalesce(?3, ''), coalesce(?4, ''), "
        "coalesce(?5, ''), coalesce(?6, ''), coalesce(?7, ''))"));
    for (int i = 0; i < notes.size(); ++i) {
        const Note& note = notes.at(i);
        insert.addBindValue(i + 1);
        insert.addBindValue(note.id);
        insert.addBindValue(note.id.toCaseFolded());
        // 上层允许 title 与 id 不同（后续轮次可能改名），两者都建入索引。
        insert.addBindValue(note.title);
        insert.addBindValue(note.title.toCaseFolded());
        insert.addBindValue(note.markdown);
        insert.addBindValue(note.markdown.toCaseFolded());
        if (!insert.exec()) {
            return fail(makeStatus(StorageError::WriteFailed,
                                   sqlFailure(insert, QStringLiteral("写入笔记《%1》 ").arg(note.id))));
        }
    }

    const bool rebuiltFts = recreateFtsTable();
    if (!db.commit()) {
        return fail(makeStatus(StorageError::WriteFailed,
                               QStringLiteral("提交索引事务失败：%1").arg(db.lastError().text())));
    }

    ftsReady_ = rebuiltFts;
    indexedCount_ = notes.size();
    return makeStatus(StorageError::None);
}

void SqliteSearchIndex::collectFtsHits(const QString& query, QStringList* foldedIds) const
{
    if (!ftsReady_ || query.size() < kTrigramMinChars) {
        return;
    }
    QSqlDatabase db = QSqlDatabase::database(connectionName_);
    QSqlQuery search(db);
    search.prepare(QStringLiteral(
        "select n.folded_id from note_fts "
        "join note n on n.rowid = note_fts.rowid "
        "where note_fts match ?1 order by bm25(note_fts)"));
    search.addBindValue(asFtsPhrase(query));
    if (!search.exec()) {
        // FTS 路径异常不影响检索结果，字面子串扫描仍会给出完整命中。
        return;
    }
    while (search.next()) {
        const QString folded = search.value(0).toString();
        if (!foldedIds->contains(folded)) {
            foldedIds->append(folded);
        }
    }
}

StorageStatus SqliteSearchIndex::collectTitleHits(const QString& queryFolded, QStringList* foldedIds) const
{
    QSqlDatabase db = QSqlDatabase::database(connectionName_);
    QSqlQuery search(db);
    // 用 instr 而不是 LIKE：查询串里的 % 和 _ 不会被解释成通配符，天然按字面匹配。
    search.prepare(QStringLiteral("select folded_id from note where instr(title_folded, ?1) > 0"));
    search.addBindValue(queryFolded);
    if (!search.exec()) {
        return makeStatus(StorageError::ReadFailed, sqlFailure(search, QStringLiteral("标题检索 ")));
    }
    while (search.next()) {
        const QString folded = search.value(0).toString();
        if (!foldedIds->contains(folded)) {
            foldedIds->append(folded);
        }
    }
    return makeStatus(StorageError::None);
}

StorageStatus SqliteSearchIndex::collectBodyHits(const QString& queryFolded, QStringList* foldedIds) const
{
    QSqlDatabase db = QSqlDatabase::database(connectionName_);
    QSqlQuery search(db);
    search.prepare(QStringLiteral("select folded_id from note where instr(body_folded, ?1) > 0"));
    search.addBindValue(queryFolded);
    if (!search.exec()) {
        return makeStatus(StorageError::ReadFailed, sqlFailure(search, QStringLiteral("正文检索 ")));
    }
    while (search.next()) {
        const QString folded = search.value(0).toString();
        if (!foldedIds->contains(folded)) {
            foldedIds->append(folded);
        }
    }
    return makeStatus(StorageError::None);
}

QString SqliteSearchIndex::makeSnippet(const QString& title, const QString& body,
                                       const QString& queryFolded)
{
    // 正文里没有该词（只有标题命中）：按 SPEC 取正文首行作摘要，正文为空时用标题。
    const qsizetype at = body.toCaseFolded().indexOf(queryFolded);
    if (at < 0) {
        QString firstLine = body.section(QLatin1Char('\n'), 0, 0).trimmed();
        if (firstLine.isEmpty()) {
            firstLine = title;
        }
        if (firstLine.size() > kSnippetFallbackChars) {
            firstLine = firstLine.left(kSnippetFallbackChars) + QStringLiteral("…");
        }
        return firstLine;
    }

    // 从原文定位和截取，保留跨行短语。单行查询的上下文折叠为一行。
    const qsizetype start = qMax(qsizetype{0}, at - kSnippetRadius);
    const qsizetype length = qMin(body.size() - start, at - start + queryFolded.size() + kSnippetRadius);
    QString piece = body.mid(start, length);
    if (!queryFolded.contains(QLatin1Char('\n')) && !queryFolded.contains(QLatin1Char('\r'))) {
        piece.replace(QStringLiteral("\r\n"), QStringLiteral(" "));
        piece.replace(QLatin1Char('\r'), QLatin1Char(' '));
        piece.replace(QLatin1Char('\n'), QLatin1Char(' '));
    }
    piece = piece.trimmed();
    if (start > 0) {
        piece.prepend(QStringLiteral("…"));
    }
    if (start + length < body.size()) {
        piece.append(QStringLiteral("…"));
    }
    return piece;
}

StorageResult<SearchHit> SqliteSearchIndex::makeHit(const QString& foldedId,
                                                   const QString& queryFolded) const
{
    StorageResult<SearchHit> result;
    QSqlDatabase db = QSqlDatabase::database(connectionName_);
    QSqlQuery fetch(db);
    fetch.prepare(QStringLiteral("select id, title, body from note where folded_id = ?1"));
    fetch.addBindValue(foldedId);
    if (!fetch.exec()) {
        result.status = makeStatus(StorageError::ReadFailed, sqlFailure(fetch, QStringLiteral("取回命中笔记 ")));
        return result;
    }
    if (!fetch.next()) {
        result.status = makeStatus(StorageError::NotFound,
                                   QStringLiteral("索引里找不到笔记 %1，请重新重建索引。").arg(foldedId));
        return result;
    }

    SearchHit hit;
    hit.id = fetch.value(0).toString(); // 真实 ID，B 点击结果时按原样发出。
    hit.title = fetch.value(1).toString();
    hit.snippet = makeSnippet(hit.title, fetch.value(2).toString(), queryFolded);
    result.value = hit;
    return result;
}

StorageResult<QList<SearchHit>> SqliteSearchIndex::search(const QString& query) const
{
    StorageResult<QList<SearchHit>> result;

    const QString trimmed = query.trimmed();
    // 空查询、或还没 rebuild 过：返回成功的空列表（SPEC 明确不算错误）。
    if (trimmed.isEmpty() || !opened_) {
        return result;
    }

    const QString queryFolded = trimmed.toCaseFolded();

    // SPEC 排序口径：标题命中优先，同组按折叠后 ID 升序，每篇只返回一项。
    QStringList titleIds;
    QStringList bodyIds;
    const StorageStatus titleStatus = collectTitleHits(queryFolded, &titleIds);
    if (!titleStatus.ok()) {
        result.status = titleStatus;
        return result;
    }
    const StorageStatus bodyStatus = collectBodyHits(queryFolded, &bodyIds);
    if (!bodyStatus.ok()) {
        result.status = bodyStatus;
        return result;
    }
    // FTS 命中作为补充召回：实测 trigram 等价子串匹配，其命中必为子串命中的子集，
    // 这里只兜住未来 SQLite 行为变化，不会让结果比子串扫描更少。
    QStringList ftsIds;
    collectFtsHits(trimmed, &ftsIds);
    for (const QString& folded : std::as_const(ftsIds)) {
        if (!bodyIds.contains(folded) && !titleIds.contains(folded)) {
            bodyIds.append(folded);
        }
    }

    std::sort(titleIds.begin(), titleIds.end());
    std::sort(bodyIds.begin(), bodyIds.end());

    QList<SearchHit> hits;
    hits.reserve(titleIds.size() + bodyIds.size());
    for (const QString& folded : std::as_const(titleIds)) {
        const StorageResult<SearchHit> one = makeHit(folded, queryFolded);
        if (!one.ok()) {
            result.status = one.status;
            return result;
        }
        hits.append(one.value);
    }
    for (const QString& folded : std::as_const(bodyIds)) {
        if (titleIds.contains(folded)) {
            continue; // 每篇只返回一项，标题命中已收录。
        }
        const StorageResult<SearchHit> one = makeHit(folded, queryFolded);
        if (!one.ok()) {
            result.status = one.status;
            return result;
        }
        hits.append(one.value);
    }

    result.value = hits;
    return result;
}

} // namespace p3
