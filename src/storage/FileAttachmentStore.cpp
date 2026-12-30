#include "FileAttachmentStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryFile>
#include <QUuid>

namespace p3 {
namespace {

using PathResult = StorageResult<QString>;

PathResult failure(StorageError code, const QString& reason)
{
    return {{}, {code, reason}};
}

bool localPath(const QString& path)
{
    const auto normalized = QDir::fromNativeSeparators(path);
    if (normalized.isEmpty() || normalized.contains(QChar::Null)
        || normalized.startsWith("//") || normalized.contains("://"))
        return false;
#ifdef Q_OS_WIN
    // A drive prefix is valid; device namespaces and NTFS alternate streams are not.
    const int afterDrive = normalized.size() >= 3 && normalized.at(0).isLetter()
        && normalized.mid(1, 2) == ":/" ? 2 : 0;
    return normalized.indexOf(':', afterDrive) < 0;
#else
    return !normalized.startsWith(':');
#endif
}

bool redirected(const QFileInfo& info)
{
    return info.isSymLink() || info.isJunction();
}

PathResult attachmentDirectory(const QString& libraryDir, bool create)
{
    const QFileInfo root(libraryDir);
    if (libraryDir.isEmpty() || redirected(root))
        return failure(StorageError::ReadFailed, QStringLiteral("请选择本地知识库目录。"));
    if (!root.exists())
        return failure(StorageError::NotFound, QStringLiteral("知识库目录不存在。"));
    const QString canonicalRoot = root.canonicalFilePath();
    if (!root.isDir() || canonicalRoot.isEmpty() || !localPath(canonicalRoot))
        return failure(StorageError::ReadFailed, QStringLiteral("无法访问知识库目录。"));

    const QDir library(canonicalRoot);
    const QString folder = QStringLiteral("attachments");
    QFileInfo dir(library.filePath(folder));
    if (create && !dir.exists() && !redirected(dir)) {
        library.mkdir(folder);
        dir.refresh(); // Another import may already have created it.
        if (!dir.exists())
            return failure(StorageError::WriteFailed, QStringLiteral("无法创建附件目录，请检查写入权限。"));
    }
    if (redirected(dir))
        return failure(StorageError::ReadFailed, QStringLiteral("附件目录不能是符号链接或目录联接。"));
    if (!dir.exists())
        return failure(StorageError::NotFound, QStringLiteral("知识库内未找到附件目录。"));
    if (!dir.isDir())
        return failure(create ? StorageError::WriteFailed : StorageError::ReadFailed,
                       QStringLiteral("附件目录名已被文件占用。"));

    const QString actual = dir.canonicalFilePath();
    if (actual.isEmpty() || QFileInfo(actual).absolutePath() != canonicalRoot)
        return failure(StorageError::ReadFailed, QStringLiteral("附件目录不在当前知识库内。"));
    return {actual, {}};
}

bool matchesHeader(const QByteArray& header, const QString& suffix)
{
    if (suffix == "png")
        return header.startsWith("\x89PNG\r\n\x1a\n");
    if (suffix == "jpg" || suffix == "jpeg")
        return header.startsWith("\xff\xd8\xff");
    return suffix == "pdf" && header.startsWith("%PDF-");
}

// Preview uses the system viewer. Check both the suffix and file signature on every open.
StorageStatus openAttachment(QFile& file, const QString& expectedDirectory = {})
{
    const QFileInfo info(file);
    if (redirected(info))
        return {StorageError::ReadFailed, QStringLiteral("请使用原始附件文件，不能使用链接。")};
    if (!info.exists())
        return {StorageError::NotFound, QStringLiteral("找不到附件，请检查文件是否已移动。")};
    if (!info.isFile() || (!expectedDirectory.isEmpty() && info.canonicalPath() != expectedDirectory))
        return {StorageError::ReadFailed, QStringLiteral("附件必须是当前目录内的普通文件。")};
    if (!file.open(QIODevice::ReadOnly))
        return {StorageError::ReadFailed, QStringLiteral("无法读取附件。%1").arg(file.errorString())};
    if (!matchesHeader(file.peek(8), info.suffix().toLower()))
        return {StorageError::ReadFailed, QStringLiteral("请使用格式与扩展名相符的 PNG、JPG、JPEG 或 PDF 文件。")};
    return {};
}

} // namespace

FileAttachmentStore::FileAttachmentStore(const QString& libraryDir)
    : libraryDir_(localPath(libraryDir) ? QDir(libraryDir).absolutePath() : QString())
{
}

StorageResult<QString> FileAttachmentStore::importFile(const QString& sourcePath)
{
    if (!localPath(sourcePath))
        return failure(StorageError::ReadFailed, QStringLiteral("请选择本地文件。"));
    QFile source(sourcePath);
    const auto status = openAttachment(source);
    if (!status.ok())
        return {{}, status};
    const auto directory = attachmentDirectory(libraryDir_, true);
    if (!directory.ok())
        return directory;

    // A same-directory temporary file cleans up partial copies on every early return.
    const QDir dir(directory.value);
    QTemporaryFile staging(dir.filePath(".p3-XXXXXX.part"));
    if (!staging.open())
        return failure(StorageError::WriteFailed, QStringLiteral("无法写入附件目录，请检查权限。"));

    // Bound memory usage and stop even if another program keeps appending data.
    const auto expected = source.size();
    if (expected <= 0)
        return failure(StorageError::ReadFailed, QStringLiteral("源附件内容为空，请检查文件。"));
    constexpr qint64 chunkSize = 256 * 1024;
    QByteArray buffer(qMin(expected, chunkSize), Qt::Uninitialized);
    qint64 remaining = expected;
    while (remaining > 0) {
        const qint64 bytes = source.read(buffer.data(), qMin(remaining, chunkSize));
        if (bytes < 0)
            return failure(StorageError::ReadFailed, QStringLiteral("读取源附件失败。%1").arg(source.errorString()));
        if (bytes == 0)
            break;
        if (staging.write(buffer.constData(), bytes) != bytes)
            return failure(StorageError::WriteFailed, QStringLiteral("复制附件失败。%1").arg(staging.errorString()));
        remaining -= bytes;
    }
    if (remaining != 0 || source.size() != expected)
        return failure(StorageError::ReadFailed, QStringLiteral("复制期间附件大小发生变化，请重新导入。"));
    if (!staging.flush())
        return failure(StorageError::WriteFailed, QStringLiteral("无法完成附件写入。%1").arg(staging.errorString()));

    const auto suffix = QFileInfo(source).suffix().toLower();
    for (int attempt = 0; attempt < 3; ++attempt) {
        const QString name = QUuid::createUuid().toString(QUuid::Id128) + '.' + suffix;
        const QString target = dir.filePath(name);
        if (QFileInfo::exists(target) || redirected(QFileInfo(target)))
            continue;
        if (staging.rename(target)) {
            staging.setAutoRemove(false);
            return {QStringLiteral("attachments/") + name, {}};
        }
        if (!QFileInfo::exists(target))
            return failure(StorageError::WriteFailed, QStringLiteral("保存附件失败。%1").arg(staging.errorString()));
    }
    return failure(StorageError::NameConflict, QStringLiteral("附件文件名冲突，请重新导入。"));
}

StorageResult<QString> FileAttachmentStore::resolve(const QString& relativePath) const
{
    if (!isAttachmentPath(relativePath))
        return failure(StorageError::ReadFailed, QStringLiteral("附件链接格式无效。"));
    const auto directory = attachmentDirectory(libraryDir_, false);
    if (!directory.ok())
        return directory;

    QFile file(QDir(directory.value).filePath(QFileInfo(relativePath).fileName()));
    const auto status = openAttachment(file, directory.value);
    if (!status.ok())
        return {{}, status};
    return {file.fileName(), {}};
}

} // namespace p3
