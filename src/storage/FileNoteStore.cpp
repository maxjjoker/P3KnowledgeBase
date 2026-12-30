#include "FileNoteStore.h"

#include <QByteArray>
#include <QFile>
#include <QFileInfo>
#include <QLockFile>
#include <QRegularExpression>
#include <QSaveFile>

#include <algorithm>

namespace p3 {
namespace {

QString invalidIdMessage()
{
    return QStringLiteral("笔记编号不合法：不能为空，且不能包含路径分隔符、控制字符、"
                          "Windows 禁用字符，不能使用设备保留名或以点结尾。");
}

StorageStatus makeStatus(StorageError code, const QString& message = QString())
{
    StorageStatus status;
    status.code = code;
    status.message = message;
    return status;
}

// Windows 下文件名非法字符与控制字符。
bool hasIllegalChar(const QString& name)
{
    static const QRegularExpression forbidden(QStringLiteral("[<>:\"/\\\\|?*\\x00-\\x1F]"));
    return forbidden.match(name).hasMatch();
}

// Windows 保留设备名（不区分大小写，含带扩展名的形式，如 CON.md）。
bool isReservedName(const QString& name)
{
    static const QStringList reserved = {
        QStringLiteral("CON"),  QStringLiteral("PRN"), QStringLiteral("AUX"),   QStringLiteral("NUL"),
        QStringLiteral("COM1"), QStringLiteral("COM2"), QStringLiteral("COM3"), QStringLiteral("COM4"),
        QStringLiteral("COM5"), QStringLiteral("COM6"), QStringLiteral("COM7"), QStringLiteral("COM8"),
        QStringLiteral("COM9"), QStringLiteral("LPT1"), QStringLiteral("LPT2"), QStringLiteral("LPT3"),
        QStringLiteral("LPT4"), QStringLiteral("LPT5"), QStringLiteral("LPT6"), QStringLiteral("LPT7"),
        QStringLiteral("LPT8"), QStringLiteral("LPT9"),
    };
    const QString stem = name.section(QLatin1Char('.'), 0, 0).toUpper();
    return reserved.contains(stem);
}

} // namespace

FileNoteStore::FileNoteStore(const QString& libraryDir)
    : dir_(QDir(libraryDir).absolutePath()),
      validRoot_(!libraryDir.isEmpty() && !libraryDir.contains(QChar::Null))
{
}

bool FileNoteStore::isLibraryUsable() const
{
    const QFileInfo info(dir_.absolutePath());
    return validRoot_ && info.exists() && info.isDir() && info.isWritable()
        && !info.isSymLink() && !info.isJunction();
}

StorageStatus FileNoteStore::checkNoteId(const QString& id)
{
    if (id.isEmpty() || id != id.trimmed()) {
        return makeStatus(StorageError::InvalidNoteId, invalidIdMessage());
    }
    if (id == QLatin1String(".") || id == QLatin1String("..")) {
        return makeStatus(StorageError::InvalidNoteId, invalidIdMessage());
    }
    if (id.contains(QLatin1Char('/')) || id.contains(QLatin1Char('\\'))) {
        return makeStatus(StorageError::InvalidNoteId, invalidIdMessage());
    }
    if (hasIllegalChar(id)) {
        return makeStatus(StorageError::InvalidNoteId, invalidIdMessage());
    }
    if (id.endsWith(QLatin1Char('.'))) {
        return makeStatus(StorageError::InvalidNoteId, invalidIdMessage());
    }
    if (isReservedName(id)) {
        return makeStatus(StorageError::InvalidNoteId, invalidIdMessage());
    }
    return makeStatus(StorageError::None);
}

StorageStatus FileNoteStore::checkCaseFoldConflict(const QStringList& ids)
{
    QStringList folded;
    folded.reserve(ids.size());
    for (const QString& id : ids) {
        folded.append(id.toCaseFolded());
    }
    std::sort(folded.begin(), folded.end());
    for (int i = 1; i < folded.size(); ++i) {
        if (folded.at(i) == folded.at(i - 1)) {
            return makeStatus(StorageError::NameConflict,
                              QStringLiteral("库内存在折叠后同名的笔记 %1，请先人工处理重复文件。")
                                  .arg(folded.at(i)));
        }
    }
    return makeStatus(StorageError::None);
}

QString FileNoteStore::pathForId(const QString& id) const
{
    return dir_.filePath(id + QLatin1String(kNoteExtension));
}

StorageStatus FileNoteStore::collectIds(QStringList* ids) const
{
    ids->clear();

    const QFileInfo dirInfo(dir_.absolutePath());
    if (!validRoot_ || !dirInfo.exists() || !dirInfo.isDir() || !dirInfo.isReadable()) {
        return makeStatus(StorageError::ReadFailed,
                          QStringLiteral("知识库目录不存在或不可读取：%1").arg(dir_.absolutePath()));
    }

    // 只取库根目录内的普通 .md 文件；目录由 Filters 排除，符号链接单独判断。
    const QFileInfoList entries =
        dir_.entryInfoList({QLatin1String("*.md")},
                           QDir::Files | QDir::NoSymLinks | QDir::Hidden | QDir::System,
                           QDir::NoSort);

    for (const QFileInfo& entry : entries) {
        if (!entry.isFile() || entry.isSymLink()
            || !entry.fileName().endsWith(QLatin1String(kNoteExtension))) {
            continue;
        }
        const QString fileName = entry.fileName();
        // 过滤条件已是 *.md，剥掉结尾 3 个字符得到笔记编号。
        const QString id = fileName.left(fileName.size() - 3);
        if (!checkNoteId(id).ok()) {
            continue; // 外部产生的异常文件名跳过，不进入列表。
        }
        ids->append(id);
    }
    return makeStatus(StorageError::None);
}

StorageStatus FileNoteStore::scanIds(QStringList* ids) const
{
    const StorageStatus collected = collectIds(ids);
    if (!collected.ok()) {
        return collected;
    }
    return checkCaseFoldConflict(*ids);
}

void FileNoteStore::matchIds(const QStringList& ids, const QString& id, QStringList* matches)
{
    matches->clear();
    const QString folded = id.toCaseFolded();
    for (const QString& candidate : ids) {
        if (candidate.toCaseFolded() == folded) {
            matches->append(candidate);
        }
    }
}

StorageResult<QList<NoteSummary>> FileNoteStore::listNotes() const
{
    StorageResult<QList<NoteSummary>> result;

    QStringList ids;
    const StorageStatus scanned = scanIds(&ids);
    if (!scanned.ok()) {
        result.status = scanned;
        return result;
    }

    // SPEC 口径：按大小写折叠后的 ID 升序。折叠序相同时按原名升序，跨机器结果一致。
    std::sort(ids.begin(), ids.end(), [](const QString& left, const QString& right) {
        const QString foldedLeft = left.toCaseFolded();
        const QString foldedRight = right.toCaseFolded();
        if (foldedLeft != foldedRight) {
            return foldedLeft < foldedRight;
        }
        return left < right;
    });

    QList<NoteSummary> summaries;
    summaries.reserve(ids.size());
    for (const QString& id : ids) {
        NoteSummary summary;
        summary.id = id;
        summary.title = id; // 首轮 title 与 id 相同。
        summaries.append(summary);
    }
    result.value = summaries;
    return result;
}

StorageResult<Note> FileNoteStore::loadNote(const NoteId& id) const
{
    StorageResult<Note> result;

    const StorageStatus idCheck = checkNoteId(id);
    if (!idCheck.ok()) {
        result.status = idCheck;
        return result;
    }

    // 以目录列举结果做折叠匹配，不依赖文件系统本身的大小写敏感性。
    QStringList ids;
    const StorageStatus scanned = scanIds(&ids);
    if (!scanned.ok()) {
        result.status = scanned;
        return result;
    }

    QStringList found;
    matchIds(ids, id, &found);
    if (found.size() > 1) {
        result.status = makeStatus(
            StorageError::NameConflict,
            QStringLiteral("编号 %1 在库内匹配到多条笔记：%2").arg(id, found.join(QStringLiteral("、"))));
        return result;
    }
    if (found.isEmpty()) {
        result.status = makeStatus(StorageError::NotFound,
                                   QStringLiteral("找不到笔记《%1》，可能已被删除或改名。").arg(id));
        return result;
    }

    return loadListedNote({found.first(), found.first()});
}

StorageResult<Note> FileNoteStore::loadListedNote(const NoteSummary& entry) const
{
    StorageResult<Note> result;
    const auto idCheck = checkNoteId(entry.id);
    if (!idCheck.ok()) return {{}, idCheck};
    const QFileInfo info(pathForId(entry.id));
    if (!info.exists()) {
        return {{}, {StorageError::NotFound, QStringLiteral("笔记已被删除或改名。")}};
    }
    if (!info.isFile() || info.isSymLink() || info.isJunction()) {
        return {{}, {StorageError::ReadFailed, QStringLiteral("笔记必须是普通文件。")}};
    }
    QFile file(info.absoluteFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        result.status = makeStatus(
            StorageError::ReadFailed,
            QStringLiteral("读取笔记《%1》失败：%2").arg(entry.id, file.errorString()));
        return result;
    }
    const QByteArray raw = file.readAll();
    if (file.error() != QFile::NoError) {
        result.status = makeStatus(
            StorageError::ReadFailed,
            QStringLiteral("读取笔记《%1》时中断：%2").arg(entry.id, file.errorString()));
        return result;
    }
    file.close();

    Note note;
    note.id = entry.id;
    note.title = entry.id;
    note.markdown = QString::fromUtf8(raw);
    result.value = note;
    return result;
}

StorageStatus FileNoteStore::saveNote(const Note& note, SaveMode mode)
{
    return writeNote(note, mode, nullptr);
}

StorageStatus FileNoteStore::updateNote(const Note& note, const QString& expectedMarkdown)
{
    return writeNote(note, SaveMode::UpdateExisting, &expectedMarkdown);
}

StorageStatus FileNoteStore::writeNote(const Note& note, SaveMode mode, const QString* expectedMarkdown)
{
    const StorageStatus idCheck = checkNoteId(note.id);
    if (!idCheck.ok()) {
        return idCheck;
    }
    if (note.title != note.id) {
        return makeStatus(StorageError::InvalidNoteId,
                          QStringLiteral("首轮笔记的 title 必须与 id 完全相同（id=%1，title=%2）。")
                              .arg(note.id, note.title));
    }

    QLockFile lock(dir_.filePath(QStringLiteral(".p3-write.lock")));
    const auto locked = lockForWrite(lock);
    if (!locked.ok()) return locked;

    QStringList ids;
    const StorageStatus scanned = scanIds(&ids);
    if (!scanned.ok()) {
        return scanned;
    }

    QStringList found;
    matchIds(ids, note.id, &found);

    if (mode == SaveMode::CreateNew) {
        if (!found.isEmpty()) {
            return makeStatus(StorageError::NameConflict,
                              QStringLiteral("已存在同名笔记《%1》，请换个标题或改为编辑已有笔记。")
                                  .arg(found.first()));
        }
    } else {
        if (found.isEmpty()) {
            return makeStatus(StorageError::NotFound,
                              QStringLiteral("找不到笔记《%1》，无法更新。").arg(note.id));
        }
        if (found.size() > 1) {
            return makeStatus(
                StorageError::NameConflict,
                QStringLiteral("编号 %1 在库内匹配到多条笔记：%2").arg(note.id, found.join(QStringLiteral("、"))));
        }
    }

    // 目标文件名沿用库内原有大小写，避免更新时产生第二个折叠同名文件。
    const QString targetId = found.isEmpty() ? note.id : found.first();
    if (expectedMarkdown) {
        // Compare the original disk text, not the editor's newline-normalized copy.
        const auto current = loadListedNote({targetId, targetId});
        if (!current.ok()) return current.status;
        if (targetId != note.id || current.value.markdown != *expectedMarkdown)
            return editConflict();
    }
    const QString targetPath = pathForId(targetId);
    const QByteArray payload = note.markdown.toUtf8();

    if (mode == SaveMode::CreateNew) {
        QFile file(targetPath);
        if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
            const QFileInfo occupied(targetPath);
            if (occupied.exists() || occupied.isSymLink()) {
                return makeStatus(StorageError::NameConflict,
                                  QStringLiteral("路径已被占用，无法新建笔记《%1》。").arg(targetId));
            }
            return makeStatus(StorageError::WriteFailed,
                              QStringLiteral("新建笔记《%1》失败：%2").arg(targetId, file.errorString()));
        }
        if (file.write(payload) != payload.size() || !file.flush()) {
            const QString reason = file.errorString();
            file.close();
            file.remove(); // 半成品不落库，库里不会留下残缺笔记。
            return makeStatus(StorageError::WriteFailed,
                              QStringLiteral("新建笔记《%1》写入不完整：%2").arg(targetId, reason));
        }
        file.close();
        return makeStatus(StorageError::None);
    }

    // QSaveFile 在同目录写临时文件，提交时原子替换。禁止失败时直接覆盖原文件。
    QSaveFile file(targetPath);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly)) {
        return makeStatus(StorageError::WriteFailed,
                          QStringLiteral("笔记《%1》无法打开保存文件：%2").arg(targetId, file.errorString()));
    }
    if (file.write(payload) != payload.size()) {
        const QString reason = file.errorString();
        file.cancelWriting();
        return makeStatus(StorageError::WriteFailed,
                          QStringLiteral("笔记《%1》临时写入失败：%2").arg(targetId, reason));
    }
    if (!file.commit()) {
        return makeStatus(StorageError::WriteFailed,
                          QStringLiteral("笔记《%1》保存失败：%2").arg(targetId, file.errorString()));
    }
    return makeStatus(StorageError::None);
}

} // namespace p3
