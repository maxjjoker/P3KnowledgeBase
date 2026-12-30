#include "FileAttachmentStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>
#include <filesystem>

namespace {

using p3::FileAttachmentStore;
using p3::StorageError;

const QString fixture = QStringLiteral("tests/fixtures/sprint3/");
const QString source = fixture + QStringLiteral("input/图谱 样例.png");
const QString preloaded = QStringLiteral("attachments/0123456789abcdef0123456789abcdef.png");

QByteArray contents(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool writeFile(const QString& path, const QByteArray& bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::NewOnly)
        && file.write(bytes) == bytes.size() && file.flush();
}

void expectFailure(const p3::StorageResult<QString>& result, StorageError expected)
{
    QCOMPARE(result.status.code, expected);
    QVERIFY(result.value.isEmpty());
    QVERIFY(!result.status.message.isEmpty());
}

bool redirectDirectory(const QString& target, const QString& link)
{
#ifdef Q_OS_WIN
    QProcess process;
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("P3_TEST_TARGET"), QDir::toNativeSeparators(target));
    env.insert(QStringLiteral("P3_TEST_LINK"), QDir::toNativeSeparators(link));
    process.setProcessEnvironment(env);
    const auto command = QStringLiteral(
        "$ErrorActionPreference='Stop'; New-Item -ItemType Junction "
        "-Path $env:P3_TEST_LINK -Target $env:P3_TEST_TARGET | Out-Null");
    process.start(qEnvironmentVariable("SystemRoot")
                      + QStringLiteral("/System32/WindowsPowerShell/v1.0/powershell.exe"),
                  { "-NoProfile", "-NonInteractive", "-Command", command });
    return process.waitForFinished(10000)
        && process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
#else
    return QFile::link(target, link);
#endif
}

} // namespace

class AttachmentTests final : public QObject
{
    Q_OBJECT
private slots:
    void importTwiceAndMoveLibrary()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        QDir root(temp.path());
        QVERIFY(root.mkdir("中文库"));
        const QDir library(root.filePath("中文库"));
        FileAttachmentStore store(library.path());
        const QByteArray bytes = contents(source);
        QVERIFY(bytes.size() > 0);
        const auto first = store.importFile(source);
        QVERIFY2(first.ok(), qPrintable(first.status.message));
        QVERIFY(p3::isAttachmentPath(first.value));
        QVERIFY(first.value.endsWith(".png"));
        const auto second = store.importFile(source);
        QVERIFY2(second.ok(), qPrintable(second.status.message));
        QVERIFY(p3::isAttachmentPath(second.value));
        QVERIFY(second.value != first.value);
        QCOMPARE(contents(source), bytes);
        for (const auto& ref : {first.value, second.value}) {
            const auto resolved = store.resolve(ref);
            QVERIFY2(resolved.ok(), qPrintable(resolved.status.message));
            QCOMPARE(resolved.value, QFileInfo(library.filePath(ref)).canonicalFilePath());
            QCOMPARE(contents(resolved.value), bytes);
        }
        QCOMPARE(QDir(library.filePath("attachments")).entryList(QDir::Files | QDir::Hidden).size(), 2);
        QVERIFY(root.rename("中文库", "移动后的库"));
        const auto moved = FileAttachmentStore(root.filePath("移动后的库")).resolve(first.value);
        QVERIFY2(moved.ok(), qPrintable(moved.status.message));
        QCOMPARE(contents(moved.value), bytes);
        expectFailure(store.resolve(first.value), StorageError::NotFound);
    }

    void preloadedAndMissing()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        FileAttachmentStore store(temp.path());
        expectFailure(store.resolve(preloaded), StorageError::NotFound);
        QVERIFY(!QFileInfo::exists(temp.filePath("attachments")));
        QVERIFY(QDir(temp.path()).mkdir("attachments"));
        const auto copy = temp.filePath(preloaded);
        QVERIFY(QFile::copy(fixture + "library/" + preloaded, copy));
        QCOMPARE(store.resolve(preloaded).value, QFileInfo(copy).canonicalFilePath());
        QVERIFY(QFile::rename(copy, copy + ".bak"));
        expectFailure(store.resolve(preloaded), StorageError::NotFound);
        QVERIFY(writeFile(copy, "no PNG here"));
        expectFailure(store.resolve(preloaded), StorageError::ReadFailed);
    }

    void rejectMalformedReferences()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        FileAttachmentStore store(temp.path());
        const QStringList bad{QString(), temp.filePath(preloaded), "../" + preloaded,
            "https://example.org/" + preloaded, "file:///" + preloaded, preloaded + "?v=1",
            "attachments/../" + preloaded, "attachments/%2e%2e/" + preloaded, preloaded + ".exe",
            preloaded + QChar::Null, QString(preloaded).replace('/', '\\')};
        for (const auto& path : bad)
            expectFailure(store.resolve(path), StorageError::ReadFailed);
        QVERIFY(!QFileInfo::exists(temp.filePath("attachments")));
    }

    void badSourceAndBlockedDestination()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        FileAttachmentStore store(temp.path());
        expectFailure(store.importFile(temp.filePath("missing.png")), StorageError::NotFound);
        expectFailure(store.importFile("https://example.org/x.pdf"), StorageError::ReadFailed);
        expectFailure(store.importFile("//host/share/x.pdf"), StorageError::ReadFailed);
        expectFailure(store.importFile(":/embedded.png"), StorageError::ReadFailed);
        expectFailure(store.importFile(source + QChar::Null), StorageError::ReadFailed);
        expectFailure(FileAttachmentStore(QString{}).importFile(source), StorageError::ReadFailed);
#ifdef Q_OS_WIN
        expectFailure(store.importFile("C:/note.md:hidden.png"), StorageError::ReadFailed);
#endif
        const auto bogus = temp.filePath("bogus.PNG");
        QVERIFY(writeFile(bogus, "text"));
        expectFailure(store.importFile(bogus), StorageError::ReadFailed);
        const auto disabled = temp.filePath("unsupported.exe");
        QVERIFY(QFile::copy(source, disabled));
        expectFailure(store.importFile(disabled), StorageError::ReadFailed);
        QVERIFY(QDir(temp.path()).mkdir("folder.png"));
        expectFailure(store.importFile(temp.filePath("folder.png")), StorageError::ReadFailed);
        QVERIFY(writeFile(temp.filePath("attachments"), "keep"));
        expectFailure(store.importFile(source), StorageError::WriteFailed);
        QCOMPARE(contents(temp.filePath("attachments")), QByteArray("keep"));
        const auto missing = temp.filePath("no-root");
        expectFailure(FileAttachmentStore(missing).importFile(source), StorageError::NotFound);
        QVERIFY(!QFileInfo::exists(missing));
    }

    void extensionsAndChunkedCopy()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        FileAttachmentStore store(temp.path());
        const QStringList suffixes{"PNG", "JpG", "JPEG", "PDF"};
        for (const QString& suffix : suffixes) {
            // Signature-only samples exercise dispatch and chunk boundaries, not image decoding.
            QByteArray bytes = suffix == "PNG" ? contents(source)
                : suffix == "PDF" ? QByteArray("%PDF-1.7\n") : QByteArray::fromHex("ffd8ffe0");
            bytes += QByteArray(1024 * 1024 + 13, 'a');
            const auto sample = temp.filePath("sample." + suffix);
            QVERIFY(writeFile(sample, bytes));
            const auto ref = store.importFile(sample);
            QVERIFY2(ref.ok(), qPrintable(ref.status.message));
            QVERIFY(ref.value.endsWith("." + suffix.toLower()));
            QCOMPARE(contents(store.resolve(ref.value).value), bytes);
        }
    }

    void directoryRedirection()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QDir root(temp.path());
        QVERIFY(root.mkdir("library"));
        QVERIFY(root.mkdir("outside"));
        const auto outside = temp.filePath("outside");
        const auto link = temp.filePath("library/attachments");
        const auto sentinel = QDir(outside).filePath(QFileInfo(preloaded).fileName());
        QVERIFY(QFile::copy(source, sentinel));
        QVERIFY2(redirectDirectory(outside, link), "Cannot create a directory junction or symlink");
        QVERIFY(QFileInfo::exists(temp.filePath("library/" + preloaded)));
        FileAttachmentStore store(temp.filePath("library"));
        expectFailure(store.resolve(preloaded), StorageError::ReadFailed);
        expectFailure(store.importFile(source), StorageError::ReadFailed);
        QCOMPARE(QDir(outside).entryList(QDir::Files | QDir::Hidden).size(), 1);
        QCOMPARE(contents(sentinel), contents(source));
    }

    void fileSymlink()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        QVERIFY(QDir(temp.path()).mkpath("lib/attachments"));
        const auto outside = temp.filePath("outside.png");
        QVERIFY(QFile::copy(source, outside));
        const auto link = temp.filePath("lib/" + preloaded);
        // QFile::link on Windows creates a shortcut, not a file symlink.
        std::error_code ec;
        std::filesystem::create_symlink(QFileInfo(outside).filesystemFilePath(),
                                        QFileInfo(link).filesystemFilePath(), ec);
        if (ec)
            QSKIP(qPrintable(QStringLiteral("File symlink creation failed, OS error %1").arg(ec.value())));
        QVERIFY(QFileInfo(link).isSymbolicLink());
        FileAttachmentStore store(temp.filePath("lib"));
        expectFailure(store.importFile(link), StorageError::ReadFailed);
        expectFailure(store.resolve(preloaded), StorageError::ReadFailed);
        QCOMPARE(contents(outside), contents(source));
    }
};

QTEST_GUILESS_MAIN(AttachmentTests)
#include "AttachmentTests.moc"
