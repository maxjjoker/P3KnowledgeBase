// S2-04 验收程序：SqliteSearchIndex 全文索引与搜索。
//
// 用法：SearchIndexTests.exe [测试根目录]
//   不带参数时使用可执行文件所在目录作为临时目录的父目录。
//   示例库从当前工作目录的 tests/fixtures/sprint2 推导，也可用第二参数覆盖。
//
// 每次测试使用独立副本，结束时由 QTemporaryDir 清理。

#include "FileNoteStore.h"
#include "SqliteSearchIndex.h"

#include <p3/Sprint2.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include <algorithm>
#include <cstdio>

namespace {

int passed = 0;
int failed = 0;

void check(bool ok, const QString& what)
{
    if (ok) {
        ++passed;
    } else {
        ++failed;
    }
    std::fputs(ok ? "  [OK]   " : "  [FAIL] ", stdout);
    std::fputs(what.toUtf8().constData(), stdout);
    std::fputs("\n", stdout);
    std::fflush(stdout);
}

void info(const QString& text)
{
    std::fputs("         ", stdout);
    std::fputs(text.toUtf8().constData(), stdout);
    std::fputs("\n", stdout);
    std::fflush(stdout);
}

void stage(const QString& text)
{
    std::fputs("\n", stdout);
    std::fputs(text.toUtf8().constData(), stdout);
    std::fputs("\n", stdout);
    std::fflush(stdout);
}

QString idsOf(const QList<p3::SearchHit>& hits)
{
    QStringList ids;
    for (const p3::SearchHit& hit : hits) {
        ids << hit.id;
    }
    return ids.isEmpty() ? QStringLiteral("(空)") : ids.join(QStringLiteral(", "));
}

bool hasId(const QList<p3::SearchHit>& hits, const QString& id)
{
    for (const p3::SearchHit& hit : hits) {
        if (hit.id == id) {
            return true;
        }
    }
    return false;
}

int indexOfId(const QList<p3::SearchHit>& hits, const QString& id)
{
    for (int i = 0; i < hits.size(); ++i) {
        if (hits.at(i).id == id) {
            return i;
        }
    }
    return -1;
}

p3::Note makeNote(const QString& id, const QString& markdown)
{
    p3::Note note;
    note.id = id;
    note.title = id;
    note.markdown = markdown;
    return note;
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    const auto args = QCoreApplication::arguments();
    const QDir parent(args.size() > 1 ? args.at(1) : QCoreApplication::applicationDirPath());
    if (!QDir().mkpath(parent.absolutePath())) {
        std::fputs("无法创建测试根目录。\n", stderr);
        return 3;
    }
    QTemporaryDir scratch(parent.absoluteFilePath(QStringLiteral("p3-s204-XXXXXX")));
    if (!scratch.isValid()) {
        std::fputs("无法创建示例库副本目录。\n", stderr);
        return 3;
    }

    std::fputs("==== S2-04 SqliteSearchIndex 验收 ====\n", stdout);
    std::fflush(stdout);
    info(QStringLiteral("测试根目录: %1").arg(scratch.path()));
    info(QStringLiteral("引擎自述: %1").arg(p3::SqliteSearchIndex::engineReport()));

    // 定位示例库（A 提供的三篇固定样例）。
    QString fixtures;
    const QStringList candidates = {
        QStringLiteral("tests/fixtures/sprint2"),
        QStringLiteral("../../tests/fixtures/sprint2"),
        QStringLiteral("../tests/fixtures/sprint2"),
        args.value(2),
    };
    for (const QString& candidate : candidates) {
        if (candidate.isEmpty()) {
            continue;
        }
        const QString abs = QDir::cleanPath(QDir(candidate).absolutePath());
        if (QFileInfo::exists(abs + QStringLiteral("/Qt入门.md"))) {
            fixtures = abs;
            break;
        }
    }
    if (fixtures.isEmpty()) {
        std::fputs("找不到 tests/fixtures/sprint2，无法执行示例库用例。\n", stdout);
        std::fflush(stdout);
        return 3;
    }
    info(QStringLiteral("示例库: %1").arg(fixtures));

    // 复制示例库到测试根目录，避免把修改写回真实 fixtures。
    const QString tempLib = scratch.path();
    const QFileInfoList sources = QDir(fixtures).entryInfoList({QStringLiteral("*.md")}, QDir::Files);
    for (const QFileInfo& entry : sources) {
        if (!QFile::copy(entry.absoluteFilePath(), scratch.filePath(entry.fileName()))) {
            info(QStringLiteral("无法复制示例笔记 %1").arg(entry.fileName()));
            return 3;
        }
    }

    // ------------------------------------------------------------------
    stage(QStringLiteral("[阶段A] 从已保存笔记构建索引（A 的快照流程）"));
    p3::FileNoteStore store(tempLib);
    QList<p3::Note> snapshot;
    {
        auto listed = store.listNotes();
        check(listed.ok(), QStringLiteral("listNotes 成功"));
        for (const p3::NoteSummary& summary : std::as_const(listed.value)) {
            auto loaded = store.loadNote(summary.id);
            if (!loaded.ok()) {
                check(false, QStringLiteral("loadNote %1 失败").arg(summary.id));
                continue;
            }
            snapshot.append(loaded.value);
        }
    }
    check(snapshot.size() == 3, QStringLiteral("快照为三篇笔记，实际 %1 篇").arg(snapshot.size()));
    {
        QStringList snapshotIds;
        for (const p3::Note& note : std::as_const(snapshot)) {
            snapshotIds << note.id;
        }
        info(QStringLiteral("快照 ID: %1").arg(snapshotIds.join(QStringLiteral(", "))));
    }

    p3::SqliteSearchIndex index;
    {
        const p3::StorageStatus built = index.rebuild(snapshot);
        check(built.ok(), QStringLiteral("rebuild 成功：%1").arg(built.message));
        check(index.indexedNoteCount() == 3, QStringLiteral("索引条目数 = 3"));
        check(index.ftsAvailable(), QStringLiteral("本机 FTS5 + trigram 影子索引建立成功"));
        info(QStringLiteral("检索模式: %1").arg(index.modeDescription()));
    }

    // 分单主验收 1：搜「队列」只命中《Qt入门》
    {
        auto hits = index.search(QStringLiteral("队列"));
        check(hits.ok(), QStringLiteral("搜「队列」返回成功"));
        check(hits.value.size() == 1, QStringLiteral("「队列」只命中 1 篇，实际: %1").arg(idsOf(hits.value)));
        check(hasId(hits.value, QStringLiteral("Qt入门")), QStringLiteral("「队列」命中《Qt入门》"));
        if (!hits.value.isEmpty()) {
            check(hits.value.first().snippet.contains(QStringLiteral("队列")),
                  QStringLiteral("摘要含关键词「队列」"));
            check(hits.value.first().id == QStringLiteral("Qt入门"),
                  QStringLiteral("返回真实 ID「Qt入门」，可直接交给 openNote"));
            info(QStringLiteral("摘要: %1").arg(hits.value.first().snippet));
        }
    }

    // 分单主验收 2：搜「Qt入门」可命中标题
    {
        auto hits = index.search(QStringLiteral("Qt入门"));
        check(hits.ok(), QStringLiteral("搜「Qt入门」返回成功"));
        check(indexOfId(hits.value, QStringLiteral("Qt入门")) == 0,
              QStringLiteral("按标题搜索命中标题本身且排在首位，实际: %1").arg(idsOf(hits.value)));
    }

    // 大小写不敏感（SPEC：不区分大小写的字面子串匹配）
    {
        auto lower = index.search(QStringLiteral("qt入门"));
        check(hasId(lower.value, QStringLiteral("Qt入门")),
              QStringLiteral("小写 qt入门 同样命中标题（大小写不敏感），实际: %1").arg(idsOf(lower.value)));
    }

    // 查询词首尾空白要 trimmed 后再匹配
    {
        auto padded = index.search(QStringLiteral("  队列  "));
        check(padded.value.size() == 1 && hasId(padded.value, QStringLiteral("Qt入门")),
              QStringLiteral("查询词首尾空白被忽略，实际: %1").arg(idsOf(padded.value)));
    }

    // 全组验收第 1 步：正文里两处 [[事件循环]] 都能检索到
    {
        auto hits = index.search(QStringLiteral("事件循环"));
        check(hits.value.size() == 3, QStringLiteral("「事件循环」命中三篇，实际: %1").arg(idsOf(hits.value)));
        check(hasId(hits.value, QStringLiteral("事件循环")), QStringLiteral("命中标题《事件循环》"));
        check(hasId(hits.value, QStringLiteral("Qt入门")), QStringLiteral("命中《Qt入门》正文的双链文字"));
        check(hasId(hits.value, QStringLiteral("信号槽")), QStringLiteral("命中《信号槽》正文的双链文字"));
        // SPEC 排序口径：标题命中优先。
        check(indexOfId(hits.value, QStringLiteral("事件循环")) == 0,
              QStringLiteral("标题命中《事件循环》排在结果首位，实际顺序: %1").arg(idsOf(hits.value)));
    }

    // SPEC 口径：标题命中优先，**同组内**按折叠 ID 升序（跨组本来就允许标题组整体在前）。
    {
        const QString word = QStringLiteral("事件");
        auto hits = index.search(word);
        QStringList titleGroup;
        QStringList bodyGroup;
        bool interleaved = false;
        bool seenBodyHit = false;
        for (const p3::SearchHit& hit : std::as_const(hits.value)) {
            // 样例库里 title 与 id 相同，可直接按标题是否含词判定命中组。
            const bool titleHit = hit.title.contains(word, Qt::CaseInsensitive);
            if (titleHit && seenBodyHit) {
                interleaved = true;
            }
            if (!titleHit) {
                seenBodyHit = true;
            }
            (titleHit ? titleGroup : bodyGroup) << hit.id.toCaseFolded();
        }
        check(!interleaved,
              QStringLiteral("标题命中整体排在正文命中之前，实际顺序: %1").arg(idsOf(hits.value)));
        QStringList sortedTitle = titleGroup;
        std::sort(sortedTitle.begin(), sortedTitle.end());
        check(titleGroup == sortedTitle,
              QStringLiteral("标题命中组内按折叠 ID 升序，实际: %1").arg(titleGroup.join(QStringLiteral(", "))));
        QStringList sortedBody = bodyGroup;
        std::sort(sortedBody.begin(), sortedBody.end());
        check(bodyGroup == sortedBody,
              QStringLiteral("正文命中组内按折叠 ID 升序，实际: %1").arg(bodyGroup.join(QStringLiteral(", "))));
    }

    // 按 ID 去重：一篇内多次出现同一词只返回一项
    {
        auto hits = index.search(QStringLiteral("事件循环"));
        QStringList seen;
        bool dup = false;
        for (const p3::SearchHit& hit : std::as_const(hits.value)) {
            if (seen.contains(hit.id)) {
                dup = true;
            }
            seen << hit.id;
        }
        check(!dup, QStringLiteral("每篇只返回一项，无重复 ID"));
    }

    // 3 字中文（FTS 路径可覆盖的长度）
    {
        auto hits = index.search(QStringLiteral("信号槽"));
        check(indexOfId(hits.value, QStringLiteral("信号槽")) == 0,
              QStringLiteral("「信号槽」标题命中排首位"));
        check(hasId(hits.value, QStringLiteral("Qt入门")), QStringLiteral("「信号槽」命中《Qt入门》正文双链"));
    }

    // 无命中
    {
        auto hits = index.search(QStringLiteral("根本不存在的词"));
        check(hits.ok() && hits.value.isEmpty(),
              QStringLiteral("无命中返回成功的空列表，实际: %1").arg(idsOf(hits.value)));
    }

    // ------------------------------------------------------------------
    stage(QStringLiteral("[阶段B] 特殊查询串：空、引号、百分号、下划线"));
    {
        auto empty = index.search(QString());
        check(empty.ok() && empty.value.isEmpty(), QStringLiteral("空查询返回成功空列表"));
        auto blank = index.search(QStringLiteral("   \t  "));
        check(blank.ok() && blank.value.isEmpty(), QStringLiteral("纯空白查询返回成功空列表"));
    }

    {
        // 双定界符按字面匹配，不被解析成 FTS 语法
        auto hits = index.search(QStringLiteral("[[事件循环]]"));
        check(hits.ok(), QStringLiteral("查「[[事件循环]]」不报错"));
        // 《事件循环》正文写的是「事件循环负责分发事件。」，不含双方括号，
        // 所以带方括号的字面串只应命中把双链写进正文的《Qt入门》与《信号槽》。
        check(hits.value.size() == 2,
              QStringLiteral("双链标记按字面命中两篇，实际: %1").arg(idsOf(hits.value)));
        check(hasId(hits.value, QStringLiteral("Qt入门")) && hasId(hits.value, QStringLiteral("信号槽")),
              QStringLiteral("双链标记命中的正是含该字面串的笔记"));
    }

    {
        auto hits = index.search(QStringLiteral("处理队列中的事件。"));
        check(hits.value.size() == 1 && hasId(hits.value, QStringLiteral("Qt入门")),
              QStringLiteral("整句带句号仍能精确命中，实际: %1").arg(idsOf(hits.value)));
    }

    {
        const QString text = QStringLiteral("第一行\n第二行");
        const QString body = QString(90, QLatin1Char('x')) + text;
        check(index.rebuild({makeNote(QStringLiteral("跨行"), body)}).ok(),
              QStringLiteral("重建含跨行短语的笔记"));
        const auto hits = index.search(text);
        check(hits.ok() && hits.value.size() == 1 && hits.value.first().snippet.contains(text),
              QStringLiteral("跨行短语命中时，摘要保留原文匹配片段"));
    }

    {
        // 百分号 / 下划线：用 instr 而非 LIKE，不会被当成通配符
        QList<p3::Note> odd;
        odd << makeNote(QStringLiteral("覆盖率"), QStringLiteral("本机 FTS5 覆盖率约 100%，字段名 a_b 与 aXb 并存。"))
            << makeNote(QStringLiteral("其他"), QStringLiteral("没有百分号也没有下划线。"));
        check(index.rebuild(odd).ok(), QStringLiteral("重建含特殊字符的批次成功"));

        auto percent = index.search(QStringLiteral("100%"));
        check(hasId(percent.value, QStringLiteral("覆盖率")),
              QStringLiteral("百分号按字面匹配（未当通配符），实际: %1").arg(idsOf(percent.value)));
        check(!hasId(percent.value, QStringLiteral("其他")),
              QStringLiteral("单个 % 不会命中不含该词的笔记"));

        auto underscore = index.search(QStringLiteral("a_b"));
        check(hasId(underscore.value, QStringLiteral("覆盖率")),
              QStringLiteral("下划线按字面匹配（未当通配符），实际: %1").arg(idsOf(underscore.value)));

        auto bare = index.search(QStringLiteral("%"));
        check(bare.ok(), QStringLiteral("只查 %% 不报错"));

        auto quote = index.search(QStringLiteral("\"引用\""));
        check(quote.ok() && quote.value.isEmpty(), QStringLiteral("查含双引号的词不报错且无命中"));
    }

    {
        // FTS5 语法关键字与注入式输入必须当普通文本
        QList<p3::Note> inject;
        inject << makeNote(QStringLiteral("注入"), QStringLiteral("内容含 '单引号'; drop table note; 与 NEAR(队列 事件) 语法串。"));
        check(index.rebuild(inject).ok(), QStringLiteral("重建含注入样本文本的批次成功"));
        auto hits = index.search(QStringLiteral("'; drop table note;"));
        check(hasId(hits.value, QStringLiteral("注入")),
              QStringLiteral("含单引号分号的查询按字面命中，未破坏 SQL"));
        // 表仍在：再次 rebuild 与 search 都正常
        check(index.rebuild(inject).ok(), QStringLiteral("样本表未被破坏，可继续重建"));
        auto near = index.search(QStringLiteral("NEAR(队列 事件)"));
        check(hasId(near.value, QStringLiteral("注入")),
              QStringLiteral("FTS 关键字串按字面匹配，实际: %1").arg(idsOf(near.value)));
    }

    {
        // 英文大小写不敏感
        QList<p3::Note> latin;
        latin << makeNote(QStringLiteral("SignalSlot"), QStringLiteral("signal and SignalSlot are here."))
              << makeNote(QStringLiteral("空正文"), QString());
        const p3::StorageStatus latinStatus = index.rebuild(latin);
        check(latinStatus.ok(), QStringLiteral("重建英文批次成功：%1").arg(latinStatus.message));
        auto lower = index.search(QStringLiteral("signal"));
        check(hasId(lower.value, QStringLiteral("SignalSlot")),
              QStringLiteral("小写 signal 命中含 SignalSlot 的笔记"));
        auto upper = index.search(QStringLiteral("SIGNAL"));
        check(hasId(upper.value, QStringLiteral("SignalSlot")), QStringLiteral("大写 SIGNAL 同样命中"));
        auto camel = index.search(QStringLiteral("SignalSlot"));
        check(hasId(camel.value, QStringLiteral("SignalSlot")), QStringLiteral("驼峰原样命中"));
        auto emptyBody = index.search(QStringLiteral("空正文"));
        check(hasId(emptyBody.value, QStringLiteral("空正文")),
              QStringLiteral("空正文笔记仍可按标题命中"));
        if (hasId(emptyBody.value, QStringLiteral("空正文"))) {
            check(!emptyBody.value.first().snippet.isEmpty(),
                  QStringLiteral("仅标题命中时摘要有内容（退化为标题）：%1").arg(emptyBody.value.first().snippet));
        }
    }

    // ------------------------------------------------------------------
    stage(QStringLiteral("[阶段C] 异常输入与重建原子性"));
    {
        p3::SqliteSearchIndex fresh;
        const p3::StorageStatus built = fresh.rebuild({});
        check(built.ok(), QStringLiteral("空快照重建成功：%1").arg(built.message));
        check(fresh.indexedNoteCount() == 0, QStringLiteral("空快照条目数 = 0"));
        auto hits = fresh.search(QStringLiteral("队列"));
        check(hits.ok() && hits.value.isEmpty(), QStringLiteral("空索引搜索返回成功空列表"));
    }

    {
        p3::SqliteSearchIndex idle;
        auto hits = idle.search(QStringLiteral("队列"));
        check(hits.ok() && hits.value.isEmpty(), QStringLiteral("未 rebuild 直接搜索返回成功空列表且不报错"));
    }

    {
        // 非法编号：必须失败并保留上一次可用索引
        QList<p3::Note> good;
        good << makeNote(QStringLiteral("保留"), QStringLiteral("这一段内容必须仍然可搜到。"));
        check(index.rebuild(good).ok(), QStringLiteral("先建立一个已知可用的索引"));

        QList<p3::Note> bad = good;
        bad.append(makeNote(QStringLiteral("bad/../name"), QStringLiteral("非法编号")));
        const p3::StorageStatus status = index.rebuild(bad);
        check(status.code == p3::StorageError::InvalidNoteId,
              QStringLiteral("非法编号返回 InvalidNoteId，实际 code=%1").arg(int(status.code)));
        info(QStringLiteral("提示文案: %1").arg(status.message));
        auto hits = index.search(QStringLiteral("必须仍然可搜到"));
        check(hasId(hits.value, QStringLiteral("保留")),
              QStringLiteral("失败重建后旧索引仍可用（原子性），实际: %1").arg(idsOf(hits.value)));
        check(index.indexedNoteCount() == 1, QStringLiteral("失败重建未改变条目数"));
    }

    {
        // 折叠后同名：按 SPEC 不做「猜一个」，直接报冲突
        QList<p3::Note> conflict;
        conflict << makeNote(QStringLiteral("Note"), QStringLiteral("大写"))
                 << makeNote(QStringLiteral("note"), QStringLiteral("小写"));
        const p3::StorageStatus status = index.rebuild(conflict);
        check(status.code == p3::StorageError::NameConflict,
              QStringLiteral("折叠同名快照返回 NameConflict，实际 code=%1").arg(int(status.code)));
        info(QStringLiteral("提示文案: %1").arg(status.message));
    }

    {
        // 连续两次重建，结果以最后一次为准（对应 B 的「连续两次替换结果」）
        QList<p3::Note> first;
        first << makeNote(QStringLiteral("第一批"), QStringLiteral("只有第一批的内容。"));
        QList<p3::Note> second;
        second << makeNote(QStringLiteral("第二批"), QStringLiteral("只有第二批的内容。"));
        check(index.rebuild(first).ok(), QStringLiteral("第一次重建成功"));
        check(index.rebuild(second).ok(), QStringLiteral("第二次重建成功"));
        check(!hasId(index.search(QStringLiteral("第一批")).value, QStringLiteral("第一批")),
              QStringLiteral("第二次重建后旧内容不再命中"));
        check(hasId(index.search(QStringLiteral("第二批")).value, QStringLiteral("第二批")),
              QStringLiteral("第二次重建后新内容可命中"));
        check(index.indexedNoteCount() == 1, QStringLiteral("重建为全量替换，条目数 = 1"));
    }

    // ------------------------------------------------------------------
    stage(QStringLiteral("[阶段D] 移除关键词后重建（全组验收第 4 步）"));
    {
        p3::FileNoteStore live(tempLib);
        auto loaded = live.loadNote(QStringLiteral("Qt入门"));
        check(loaded.ok(), QStringLiteral("读取《Qt入门》成功"));

        QString edited = loaded.value.markdown;
        edited.replace(QStringLiteral("队列"), QString());
        // 全组验收第 4 步要求「删掉两处 [[事件循环]]」，替换文字不能残留该词，
        // 否则索引仍会命中，无法验证移除效果。
        edited.replace(QStringLiteral("先看 [[事件循环]]，练习后再读 [[事件循环]]。"),
                       QStringLiteral("先看底层分发，练习后再读同一篇。"));
        p3::Note changed = loaded.value;
        changed.markdown = edited;
        const p3::StorageStatus saved = live.saveNote(changed, p3::SaveMode::UpdateExisting);
        check(saved.ok(), QStringLiteral("保存修改成功：%1").arg(saved.message));

        // A 的刷新流程：重新列举 + 重新读取 + rebuild
        QList<p3::Note> refreshed;
        auto listed = live.listNotes();
        check(listed.ok(), QStringLiteral("刷新后列举成功"));
        for (const p3::NoteSummary& summary : std::as_const(listed.value)) {
            auto item = live.loadNote(summary.id);
            if (item.ok()) {
                refreshed.append(item.value);
            }
        }
        check(index.rebuild(refreshed).ok(), QStringLiteral("按新快照重建成功"));

        auto queue = index.search(QStringLiteral("队列"));
        check(queue.value.isEmpty(),
              QStringLiteral("删掉「队列」并重建后搜索为空，实际: %1").arg(idsOf(queue.value)));

        auto loop = index.search(QStringLiteral("事件循环"));
        check(hasId(loop.value, QStringLiteral("事件循环")),
              QStringLiteral("重建后《事件循环》仍可命中，实际: %1").arg(idsOf(loop.value)));
        // 本次只改《Qt入门》，《信号槽》正文里的 [[事件循环]] 不受影响，应继续命中。
        check(hasId(loop.value, QStringLiteral("信号槽")),
              QStringLiteral("未被修改的《信号槽》仍命中「事件循环」，实际: %1").arg(idsOf(loop.value)));
        check(!hasId(loop.value, QStringLiteral("Qt入门")),
              QStringLiteral("《Qt入门》双链被改写为普通文字后不再作为该词命中，实际: %1").arg(idsOf(loop.value)));
        info(QStringLiteral("「事件循环」重建后命中: %1").arg(idsOf(loop.value)));
    }

    // ------------------------------------------------------------------
    stage(QStringLiteral("[阶段E] 复现全组验收第 1 条（搜索 → 打开笔记链路）"));
    {
        for (const QFileInfo& entry : sources) {
            QFile::remove(tempLib + QLatin1Char('/') + entry.fileName());
            QFile::copy(entry.absoluteFilePath(), tempLib + QLatin1Char('/') + entry.fileName());
        }
        QList<p3::Note> restored;
        auto listed = store.listNotes();
        for (const p3::NoteSummary& summary : std::as_const(listed.value)) {
            auto item = store.loadNote(summary.id);
            if (item.ok()) {
                restored.append(item.value);
            }
        }
        check(index.rebuild(restored).ok(), QStringLiteral("恢复示例库后重建成功"));

        auto hits = index.search(QStringLiteral("队列"));
        check(hits.value.size() == 1 && hits.value.first().id == QStringLiteral("Qt入门"),
              QStringLiteral("搜「队列」得到可打开的真实 ID"));
        if (!hits.value.isEmpty()) {
            auto opened = store.loadNote(hits.value.first().id);
            check(opened.ok(), QStringLiteral("用搜索结果 ID 调 openNote 能读到笔记"));
            check(opened.value.markdown.count(QStringLiteral("[[事件循环]]")) == 2,
                  QStringLiteral("《Qt入门》正文确有 2 处 [[事件循环]]，实际 %1 处")
                      .arg(opened.value.markdown.count(QStringLiteral("[[事件循环]]"))));
        }

        // 重启等价路径：新建实例重新 rebuild，结果一致（索引不落盘，靠 Markdown 重建）
        p3::SqliteSearchIndex reopened;
        check(reopened.rebuild(restored).ok(), QStringLiteral("模拟重启后重建成功"));
        auto again = reopened.search(QStringLiteral("队列"));
        check(again.value.size() == 1 && again.value.first().id == QStringLiteral("Qt入门"),
              QStringLiteral("重启后搜索「队列」结果与重启前一致"));
    }

    std::fputs("\n==== 结果 ====\n", stdout);
    std::printf("通过 %d 项, 失败 %d 项\n", passed, failed);
    std::fflush(stdout);
    return failed == 0 ? 0 : 1;
}
