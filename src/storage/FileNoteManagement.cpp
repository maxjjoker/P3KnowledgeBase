#include "FileNoteStore.h"

#include <QFile>
#include <QFileInfo>
#include <QLockFile>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QUuid>

#include <algorithm>
#include <utility>

namespace p3 {
namespace {

bool redirected(const QFileInfo& info)
{
    return info.isSymLink() || info.isJunction();
}

bool occupied(const QString& path)
{
    const QFileInfo info(path);
    return info.exists() || redirected(info);
}

// Both components below the library (.trash and the token folder) must be real children.
bool plainChild(const QDir& parent, const QFileInfo& child)
{
    const QString canonical = parent.canonicalPath();
    return !canonical.isEmpty() && !redirected(child) && child.exists()
        && child.canonicalPath() == canonical;
}

StorageStatus checkTrash(const QDir& library, bool create)
{
    const auto name = QStringLiteral(".trash");
    if (!library.exists() || redirected(QFileInfo(library.path())))
        return {StorageError::ReadFailed, QStringLiteral("请选择实际存在的本地知识库目录。")};
    if (!occupied(library.filePath(name))) {
        if (!create)
            return {StorageError::NotFound, QStringLiteral("知识库中尚无回收站。")};
        if (!library.mkdir(name))
            return {StorageError::WriteFailed, QStringLiteral("无法创建回收站，请检查写入权限。")};
    }
    const QFileInfo info(library.filePath(name));
    if (!plainChild(library, info) || !info.isDir() || !info.isReadable())
        return {StorageError::ReadFailed, QStringLiteral("回收站必须是库内可读的普通目录。")};
    return {};
}

// Store the UTC deletion time in the token. The original .md file keeps its name,
// bytes and modification time, so a move never needs a separate metadata write.
QDateTime deletionTime(const QString& token)
{
    static const QRegularExpression format(QStringLiteral("\\A([0-9]{1,15})-[0-9a-f]{32}\\z"));
    const auto match = format.match(token);
    if (!match.hasMatch()) return {};
    return QDateTime::fromMSecsSinceEpoch(match.captured(1).toLongLong()).toUTC();
}

StorageResult<TrashEntry> trashEntry(const QDir& trash, const QString& token)
{
    const auto deletedAt = deletionTime(token);
    if (!deletedAt.isValid())
        return {{}, {StorageError::InvalidNoteId, QStringLiteral("回收站记录编号不合法。")}};
    const QFileInfo folder(trash.filePath(token));
    if (!folder.exists() && !redirected(folder))
        return {{}, {StorageError::NotFound, QStringLiteral("回收站记录已不存在。")}};
    if (!plainChild(trash, folder) || !folder.isDir())
        return {{}, {StorageError::ReadFailed, QStringLiteral("回收站记录目录不可用。")}};

    const QDir dir(folder.absoluteFilePath());
    const auto entries = dir.entryInfoList({"*.md"}, QDir::Files | QDir::Hidden | QDir::System);
    if (entries.size() != 1 || !entries.first().isFile() || !plainChild(dir, entries.first())
        || !entries.first().fileName().endsWith(".md"))
        return {{}, {StorageError::ReadFailed, QStringLiteral("回收站中的笔记文件缺失或格式不正确。")}};
    const auto id = entries.first().fileName().chopped(3);
    const auto valid = FileNoteStore::checkNoteId(id);
    if (!valid.ok()) return {{}, valid};
    return {{token, id, deletedAt}, {}};
}

StorageResult<QByteArray> readFile(const QDir& library, const QString& path)
{
    const QFileInfo info(path);
    QFile file(path);
    if (!info.isFile() || !plainChild(library, info) || !file.open(QIODevice::ReadOnly))
        return {{}, {StorageError::ReadFailed, QStringLiteral("无法安全读取《%1》。").arg(info.fileName())}};
    const auto data = file.readAll();
    if (file.error() != QFile::NoError || !data.isValidUtf8())
        return {{}, {StorageError::ReadFailed, QStringLiteral("《%1》读取失败或编码不是 UTF-8。").arg(info.fileName())}};
    return {data, {}};
}

struct Change {
    QString from;
    QString to;
    QByteArray before;
    QByteArray after;
    bool backedUp = false;
    bool published = false;
};

// Prepare every new version before moving the first original. The non-overwriting
// two-step move also handles case-only renames on case-insensitive filesystems.
StorageStatus publish(const QDir& library, QList<Change>& changes)
{
    QTemporaryDir staging(library.filePath(".p3-rename-XXXXXX"));
    if (!staging.isValid())
        return {StorageError::WriteFailed, QStringLiteral("无法创建重命名暂存目录。")};
    const QDir work(staging.path());
    if (!work.mkdir("before") || !work.mkdir("after"))
        return {StorageError::WriteFailed, QStringLiteral("无法准备重命名备份。")};
    const QDir before(work.filePath("before"));
    const QDir after(work.filePath("after"));

    for (const auto& item : std::as_const(changes)) {
        QFile next(after.filePath(item.to));
        if (!next.open(QIODevice::WriteOnly | QIODevice::NewOnly)
            || next.write(item.after) != item.after.size() || !next.flush())
            return {StorageError::WriteFailed, QStringLiteral("暂存《%1》失败，未修改原笔记。").arg(item.from)};
#ifndef Q_OS_WIN
        if (!next.setPermissions(QFile::permissions(library.filePath(item.from))))
            return {StorageError::WriteFailed, QStringLiteral("无法保留笔记权限。")};
#endif
    }

    auto undo = [&](StorageStatus error) {
        bool complete = true;
        for (auto it = changes.crbegin(); it != changes.crend(); ++it) {
            if (!it->backedUp) continue;
            const QString target = library.filePath(it->to);
            if (it->published) {
                // Never roll back over another editor's work.
                const auto current = readFile(library, target);
                if (!current.ok() || current.value != it->after
                    || !QFile::rename(target, after.filePath(it->to))) {
                    complete = false;
                    continue;
                }
            }
            const QString original = library.filePath(it->from);
            if (occupied(original) || !QFile::rename(before.filePath(it->from), original))
                complete = false;
        }
        if (!complete) {
            staging.setAutoRemove(false);
            return StorageStatus{StorageError::WriteFailed, QStringLiteral(
                "部分笔记无法回滚，请停止编辑并核对备份目录 %1").arg(before.path())};
        }
        return error;
    };

    for (auto& item : changes) {
        const auto original = library.filePath(item.from);
        const auto target = library.filePath(item.to);
        const auto current = readFile(library, original);
        if (!current.ok()) return undo(current.status);
        if (current.value != item.before)
            return undo({StorageError::NameConflict, QStringLiteral("《%1》在重命名期间被修改，请重新打开。").arg(item.from)});
        if (!QFile::rename(original, before.filePath(item.from)))
            return undo({StorageError::WriteFailed, QStringLiteral("备份《%1》失败，请检查占用和权限。").arg(item.from)});
        item.backedUp = true;
        // An external editor can replace a file between our last read and the move.
        const auto captured = readFile(before, before.filePath(item.from));
        if (!captured.ok() || captured.value != item.before)
            return undo({StorageError::NameConflict, QStringLiteral("备份时《%1》发生变化，已停止改名。").arg(item.from)});
        if (occupied(target))
            return undo({StorageError::NameConflict, QStringLiteral("目标《%1》已被占用。").arg(item.to)});
        if (!QFile::rename(after.filePath(item.to), target))
            return undo({StorageError::WriteFailed, QStringLiteral("写入《%1》失败。").arg(item.to)});
        item.published = true;
    }
    return {};
}

} // namespace

StorageStatus FileNoteStore::lockForWrite(QLockFile& lock) const
{
    if (!validRoot_ || !dir_.exists() || redirected(QFileInfo(dir_.path()))
        || redirected(QFileInfo(dir_.filePath(".p3-write.lock"))) || !lock.tryLock(0))
        return {StorageError::WriteFailed, QStringLiteral("无法锁定知识库，请检查目录和权限，或等待其他写入完成。")};
    return {};
}

StorageStatus FileNoteStore::checkExpected(const Note& expected) const
{
    const auto current = loadNote(expected.id);
    if (!current.ok()) return current.status;
    if (current.value.id != expected.id || expected.title != expected.id
        || current.value.markdown != expected.markdown)
        return editConflict();
    return {};
}

StorageStatus FileNoteStore::moveToTrash(const Note& expected)
{
    QLockFile lock(dir_.filePath(".p3-write.lock"));
    const auto locked = lockForWrite(lock);
    if (!locked.ok()) return locked;
    const auto checked = checkExpected(expected);
    if (!checked.ok()) return checked;
    const auto ready = checkTrash(dir_, true);
    if (!ready.ok()) return ready;

    const QDir trash(dir_.filePath(".trash"));
    const QString token = QString::number(QDateTime::currentMSecsSinceEpoch()) + '-'
        + QUuid::createUuid().toString(QUuid::Id128);
    if (!trash.mkdir(token))
        return {StorageError::WriteFailed, QStringLiteral("无法为笔记创建回收站目录。")};
    const QDir folder(trash.filePath(token));
    const QString source = pathForId(expected.id);
    if (!plainChild(trash, QFileInfo(folder.path())) || !plainChild(dir_, QFileInfo(source))
        || !QFile::rename(source, folder.filePath(expected.id + ".md"))) {
        trash.rmdir(token);
        return {StorageError::WriteFailed, QStringLiteral("无法移入回收站，请检查文件是否被占用。")};
    }
    return {};
}

StorageResult<QList<TrashEntry>> FileNoteStore::listTrash() const
{
    if (!validRoot_)
        return {{}, {StorageError::ReadFailed, QStringLiteral("无效的知识库目录。")}};
    const auto ready = checkTrash(dir_, false);
    if (ready.code == StorageError::NotFound) return {};
    if (!ready.ok()) return {{}, ready};
    const QDir trash(dir_.filePath(".trash"));
    QList<TrashEntry> entries;
    for (const auto& token : trash.entryList(QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot)) {
        const auto entry = trashEntry(trash, token);
        if (entry.ok()) entries.append(entry.value); // One damaged record must not hide intact versions.
    }
    std::sort(entries.begin(), entries.end(), [](const TrashEntry& a, const TrashEntry& b) {
        return a.deletedAt == b.deletedAt ? a.token > b.token : a.deletedAt > b.deletedAt;
    });
    return {entries, {}};
}

StorageStatus FileNoteStore::restoreNote(const QString& token)
{
    QLockFile lock(dir_.filePath(".p3-write.lock"));
    const auto locked = lockForWrite(lock);
    if (!locked.ok()) return locked;
    const auto ready = checkTrash(dir_, false);
    if (!ready.ok()) return ready;
    const QDir trash(dir_.filePath(".trash"));
    const auto entry = trashEntry(trash, token);
    if (!entry.ok()) return entry.status;

    QStringList ids, matches;
    const auto scanned = scanIds(&ids);
    if (!scanned.ok()) return scanned;
    matchIds(ids, entry.value.id, &matches);
    const QString target = pathForId(entry.value.id);
    if (!matches.isEmpty() || occupied(target))
        return {StorageError::NameConflict, QStringLiteral("已有同名笔记《%1》，请先将现有笔记改名。").arg(entry.value.id)};
    const QDir folder(trash.filePath(token));
    if (!QFile::rename(folder.filePath(entry.value.id + ".md"), target))
        return {StorageError::WriteFailed, QStringLiteral("无法恢复笔记，请检查目录权限。")};
    trash.rmdir(token);
    return {};
}

StorageStatus FileNoteStore::renameNote(const Note& expected, const QString& newId,
                                        const LinkRewriter& rewrite)
{
    const auto valid = checkNoteId(newId);
    if (!valid.ok()) return valid;
    if (newId.contains('[') || newId.contains(']'))
        return {StorageError::InvalidNoteId, QStringLiteral("双链标题不能含有方括号。")};
    if (!rewrite)
        return {StorageError::WriteFailed, QStringLiteral("未提供双链更新方法。")};
    QLockFile lock(dir_.filePath(".p3-write.lock"));
    const auto locked = lockForWrite(lock);
    if (!locked.ok()) return locked;
    const auto checked = checkExpected(expected);
    if (!checked.ok()) return checked;
    if (newId == expected.id) return {};

    const auto entries = listNotes();
    if (!entries.ok()) return entries.status;
    for (const auto& entry : entries.value) {
        if (entry.id != expected.id && entry.id.toCaseFolded() == newId.toCaseFolded())
            return {StorageError::NameConflict, QStringLiteral("已有同名笔记《%1》。").arg(newId)};
    }

    QList<Change> changes;
    bool found = false;
    for (const auto& entry : entries.value) {
        const bool target = entry.id == expected.id;
        const auto raw = readFile(dir_, pathForId(entry.id));
        if (!raw.ok()) return raw.status;
        const auto markdown = QString::fromUtf8(raw.value);
        if (target && markdown != expected.markdown) return editConflict();
        found |= target;
        QString updated;
        try {
            updated = rewrite(markdown);
        } catch (...) {
            return {StorageError::WriteFailed, QStringLiteral("无法改写《%1》的双链，未更改原文件。").arg(entry.id)};
        }
        if (!target && updated == markdown) continue;
        auto bytes = updated.toUtf8();
        if (raw.value.startsWith("\xef\xbb\xbf")) bytes.prepend("\xef\xbb\xbf");
        changes.append({entry.id + ".md", (target ? newId : entry.id) + ".md", raw.value, bytes});
    }
    if (!found) return editConflict();
    return publish(dir_, changes);
}

} // namespace p3
