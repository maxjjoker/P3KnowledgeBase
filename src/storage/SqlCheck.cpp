#include "SqliteSearchIndex.h"

#include <QDebug>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QUuid>
#include <QVariant>

namespace p3 {
namespace {
// Never write a test record into the user's note index or library.
// All SQL handles leave scope before removeDatabase and directory cleanup.
QString checkFile(const QString& connection, const QString& path, SqlCheck& result)
{
    auto db = QSqlDatabase::addDatabase("QSQLITE", connection);
    db.setDatabaseName(path);
    if (!db.open()) return QStringLiteral("创建文件失败 · ") + db.lastError().text();
    const QString token = QUuid::createUuid().toString(QUuid::Id128);
    {
        QSqlQuery write(db);
        if (!write.exec("CREATE TABLE probe (id INTEGER PRIMARY KEY, title TEXT, token TEXT)"))
            return QStringLiteral("建表失败 · ") + write.lastError().text();
        if (!write.prepare("INSERT INTO probe(id, title, token) VALUES (1, ?, ?)"))
            return QStringLiteral("准备写入失败 · ") + write.lastError().text();
        write.addBindValue(QStringLiteral("知识库自检"));
        write.addBindValue(token);
        if (!write.exec()) return QStringLiteral("写入失败 · ") + write.lastError().text();
    }
    db.close();
    const QFileInfo file(path);
    if (!file.isFile() || file.size() <= 0) return QStringLiteral("未找到已写入的 SQLite 文件。");
    result.fileResult = QStringLiteral("已创建 %1  ·  %2 字节").arg(file.fileName()).arg(file.size());
    db.setConnectOptions("QSQLITE_OPEN_READONLY");
    if (!db.open()) return QStringLiteral("只读重开失败 · ") + db.lastError().text();
    QSqlQuery read(db);
    if (!read.exec("SELECT id, title, token, sqlite_version() FROM probe WHERE id=1") || !read.next())
        return QStringLiteral("读取 probe 表失败 · ") + read.lastError().text();
    if (read.value(0).toInt() != 1 || read.value(1).toString() != QStringLiteral("知识库自检")
        || read.value(2).toString() != token)
        return QStringLiteral("读回的数据与本次写入不一致。");
    result.version = read.value(3).toString();
    result.rowResult = QStringLiteral("probe  ·  id = %1  ·  title = %2  ·  读回 1 行")
        .arg(read.value(0).toInt()).arg(read.value(1).toString());
    return {};
}
}

SqlCheck SqliteSearchIndex::checkSql(bool current) const
{
    SqlCheck result;
    result.drivers = QSqlDatabase::drivers();
    if (!result.drivers.contains("QSQLITE")) {
        result.error = QStringLiteral("QSQLITE driver not loaded\n请检查程序目录的 sqldrivers/qsqlite.dll 与 Qt 版本，完整解压后重启。");
        return result;
    }
    QTemporaryDir folder;
    if (!folder.isValid()) {
        result.error = QStringLiteral("无法创建临时目录 · ") + folder.errorString();
        return result;
    }
    const auto name = "p3-probe-" + QUuid::createUuid().toString(QUuid::Id128);
    result.error = checkFile(name, folder.filePath("p3-check.sqlite"), result);
    QSqlDatabase::removeDatabase(name);
    if (!result.error.isEmpty()) return result;
    if (!current || !opened_ || !QSqlDatabase::contains(connectionName_)) {
        result.error = QStringLiteral("当前笔记索引尚未更新，请先在主窗口重试刷新。");
        return result;
    }
    auto db = QSqlDatabase::database(connectionName_, false);
    if (!db.isOpen()) {
        result.error = QStringLiteral("当前笔记索引连接已关闭。");
        return result;
    }
    QSqlQuery notes(db);
    if (!notes.exec("SELECT count(*), (SELECT title FROM note ORDER BY rowid LIMIT 1) FROM note")
        || !notes.next()) {
        result.error = QStringLiteral("读取 note 表失败 · ") + notes.lastError().text();
        return result;
    }
    const int count = notes.value(0).toInt();
    if (count != indexedCount_) {
        result.error = QStringLiteral("索引数量不一致，请重试刷新。");
        return result;
    }
    result.indexResult = QStringLiteral("note  ·  %1 篇").arg(count);
    if (count) result.indexResult += QStringLiteral("  ·  首行《%1》").arg(notes.value(1).toString());
    result.indexResult += ftsReady_ ? QStringLiteral("  ·  FTS5") : QStringLiteral("  ·  子串检索");
    return result;
}
} // namespace p3
