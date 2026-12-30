#include "FileNoteStore.h"

#include <QFile>
#include <QLockFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>
#include <stdexcept>

namespace {
using namespace p3;

Note note(const QString& id, const QString& text)
{
    return {id, id, text};
}

bool write(const QString& path, const QByteArray& data)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly | QIODevice::NewOnly)
        && f.write(data) == data.size() && f.flush();
}

QByteArray bytes(const QString& path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray{};
}

bool directoryLink(const QString& target, const QString& link)
{
#ifdef Q_OS_WIN
    QProcess proc;
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("P3_TEST_TARGET", QDir::toNativeSeparators(target));
    env.insert("P3_TEST_LINK", QDir::toNativeSeparators(link));
    proc.setProcessEnvironment(env);
    proc.start(qEnvironmentVariable("SystemRoot") + "/System32/WindowsPowerShell/v1.0/powershell.exe",
               {"-NonInteractive", "-NoProfile", "-Command",
                "$ErrorActionPreference='Stop'; New-Item -ItemType Junction "
                "-Path $env:P3_TEST_LINK -Target $env:P3_TEST_TARGET | Out-Null"});
    return proc.waitForFinished(10000) && proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0;
#else
    return QFile::link(target, link);
#endif
}

QString identity(const QString& markdown)
{
    return markdown;
}

} // namespace

class NoteManagementTests final : public QObject
{
    Q_OBJECT
private slots:
    void multipleVersionsSurviveRestart()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        FileNoteStore store(dir.path());
        const auto first = note("课程", "第一版\r\n[[课程]]");
        const auto second = note("课程", "第二版");
        QVERIFY(store.listTrash().ok());
        QVERIFY(store.listTrash().value.isEmpty());
        QVERIFY(!QFileInfo::exists(dir.filePath(".trash")));
        QVERIFY(store.saveNote(first, SaveMode::CreateNew).ok());
        QVERIFY(store.moveToTrash(first).ok());
        QVERIFY(store.listNotes().value.isEmpty());
        const auto entries = store.listTrash();
        QVERIFY(entries.ok());
        QCOMPARE(entries.value.size(), 1);
        const auto token = entries.value.first().token;
        QVERIFY(!token.isEmpty());
        QVERIFY(entries.value.first().deletedAt.isValid());
        QCOMPARE(entries.value.first().id, first.id);
        QVERIFY(store.saveNote(second, SaveMode::CreateNew).ok());
        QCOMPARE(store.restoreNote(token).code, StorageError::NameConflict);
        QCOMPARE(store.loadNote(first.id).value.markdown, second.markdown);
        QVERIFY(store.moveToTrash(second).ok());
        FileNoteStore reopened(dir.path());
        const auto versions = reopened.listTrash();
        QVERIFY(versions.ok());
        QCOMPARE(versions.value.size(), 2);
        QVERIFY(versions.value.first().token != versions.value.last().token);
        QVERIFY(versions.value.first().deletedAt >= versions.value.last().deletedAt);
        QVERIFY(reopened.restoreNote(token).ok());
        QCOMPARE(reopened.loadNote(first.id).value.markdown, first.markdown);
        QCOMPARE(reopened.restoreNote(token).code, StorageError::NotFound);
        QCOMPARE(reopened.listTrash().value.size(), 1);
    }

    void invalidInputAndNameConflicts()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        FileNoteStore store(dir.path());
        const auto n = note("A", "body");
        QVERIFY(store.saveNote(n, SaveMode::CreateNew).ok());
        QVERIFY(store.saveNote(note("B", "B text"), SaveMode::CreateNew).ok());
        for (const QString& bad : QStringList{"", " ", " [", "[a", "b]", "../escape", "nul", "a:", "a."})
            QCOMPARE(store.renameNote(n, bad, identity).code, StorageError::InvalidNoteId);
        QCOMPARE(store.renameNote(n, "b", identity).code, StorageError::NameConflict);
        QVERIFY(!store.renameNote(n, "C", {}).ok());
        QVERIFY(!store.moveToTrash(note("../escape", "body")).ok());
        for (const QString& token : QStringList{"", "../A", ".trash", dir.path(), "bad", "\\..\\A"})
            QVERIFY(!store.restoreNote(token).ok());
        QCOMPARE(store.loadNote("A").value.markdown, n.markdown);
        QVERIFY(store.moveToTrash(n).ok());
        const auto entries = store.listTrash();
        QCOMPARE(entries.value.size(), 1);
        QVERIFY(store.saveNote(note("a", "case conflict"), SaveMode::CreateNew).ok());
        QCOMPARE(store.restoreNote(entries.value.first().token).code, StorageError::NameConflict);
        QCOMPARE(store.loadNote("a").value.markdown, "case conflict");
    }

    void staleExpectedAndCompetingWriter()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        FileNoteStore store(dir.path());
        const auto old = note("Qt", "old");
        const auto current = note("Qt", "current");
        QVERIFY(store.saveNote(current, SaveMode::CreateNew).ok());
        QCOMPARE(store.moveToTrash(old).code, StorageError::NameConflict);
        QCOMPARE(store.renameNote(old, "新名", identity).code, StorageError::NameConflict);
        QCOMPARE(store.moveToTrash(note("qt", "current")).code, StorageError::NameConflict);
        QLockFile lock(dir.filePath(".p3-write.lock"));
        QVERIFY(lock.tryLock(0));
        QCOMPARE(store.renameNote(current, "新名", identity).code, StorageError::WriteFailed);
        QCOMPARE(store.moveToTrash(current).code, StorageError::WriteFailed);
        lock.unlock();
        QVERIFY(store.moveToTrash(current).ok());
        const auto entries = store.listTrash();
        QCOMPARE(entries.value.size(), 1);
        QVERIFY(lock.tryLock(0));
        QCOMPARE(store.restoreNote(entries.value.first().token).code, StorageError::WriteFailed);
        lock.unlock();
        QCOMPARE(store.listTrash().value.size(), 1);
    }

    void rewriteAllLiveNotesIncludingSelf()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        FileNoteStore store(dir.path());
        const auto n = note("Qt", "self [[Qt]]\r\n");
        const QByteArray bom = QByteArray::fromHex("efbbbf");
        QVERIFY(write(dir.filePath("Qt.md"), bom + n.markdown.toUtf8()));
        QVERIFY(write(dir.filePath("来源.md"), "[[Qt]]\r\n[[Qt]]"));
        QVERIFY(write(dir.filePath("孤立.md"), "stable"));
        QVERIFY(QDir(dir.path()).mkdir("attachments"));
        QVERIFY(write(dir.filePath("attachments/binary.md"), "[[Qt]]"));
        const auto trashed = note("Gone", "[[Qt]]");
        QVERIFY(store.saveNote(trashed, SaveMode::CreateNew).ok());
        QVERIFY(store.moveToTrash(trashed).ok());
        int invocations = 0;
        auto rewrite = [&invocations](QString body) {
            ++invocations;
            return body.replace("[[Qt]]", "[[QT]]");
        };
        const auto status = store.renameNote(n, "QT", rewrite);
        QVERIFY2(status.ok(), qPrintable(status.message));
        QCOMPARE(invocations, 3);
        QCOMPARE(store.loadNote("qt").value.id, "QT");
        QCOMPARE(bytes(dir.filePath("QT.md")), bom + "self [[QT]]\r\n");
        QCOMPARE(bytes(dir.filePath("来源.md")), "[[QT]]\r\n[[QT]]");
        QCOMPARE(bytes(dir.filePath("孤立.md")), "stable");
        QCOMPARE(bytes(dir.filePath("attachments/binary.md")), "[[Qt]]");
        const auto entries = store.listTrash();
        QCOMPARE(entries.value.size(), 1);
        QVERIFY(store.restoreNote(entries.value.first().token).ok());
        QCOMPARE(store.loadNote("Gone").value.markdown, "[[Qt]]");
        const auto saved = store.loadNote("QT");
        QVERIFY(saved.ok());
        QVERIFY(store.renameNote(saved.value, "新笔记", identity).ok());
        QVERIFY(!QFileInfo::exists(dir.filePath("QT.md")));
        QCOMPARE(bytes(dir.filePath("新笔记.md")), bom + "self [[QT]]\r\n");
    }

    void lateConflictRestoresEarlierEdits()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        FileNoteStore store(dir.path());
        const auto n = note("Z", "target");
        QVERIFY(store.saveNote(n, SaveMode::CreateNew).ok());
        QVERIFY(write(dir.filePath("A.md"), "[[Z]]"));
        bool occupied = false;
        auto rewrite = [&](QString body) {
            if (!occupied) occupied = write(dir.filePath("New.md"), "external");
            return body.replace("[[Z]]", "[[New]]");
        };
        const auto result = store.renameNote(n, "New", rewrite);
        QVERIFY(occupied);
        QVERIFY(!result.ok());
        QCOMPARE(bytes(dir.filePath("A.md")), "[[Z]]");
        QCOMPARE(bytes(dir.filePath("Z.md")), "target");
        QCOMPARE(bytes(dir.filePath("New.md")), "external");
        QVERIFY(QDir(dir.path()).entryList({".p3-rename-*"}, QDir::Dirs | QDir::Hidden).isEmpty());
    }

    void externalChangeDuringRewrite()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        FileNoteStore store(dir.path());
        const auto n = note("A", "original");
        QVERIFY(store.saveNote(n, SaveMode::CreateNew).ok());
        bool edited = false;
        auto callback = [&](const QString& body) {
            QFile f(dir.filePath("A.md"));
            edited = f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write("other") == 5;
            return body;
        };
        QVERIFY(!store.renameNote(n, "B", callback).ok());
        QVERIFY(edited);
        QCOMPARE(bytes(dir.filePath("A.md")), "other");
        QVERIFY(!QFileInfo::exists(dir.filePath("B.md")));
    }

    void malformedInputNeverChangesFiles()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        FileNoteStore store(dir.path());
        const auto n = note("A", "[[A]]");
        QVERIFY(store.saveNote(n, SaveMode::CreateNew).ok());
        const auto failed = store.renameNote(n, "B", [](const QString&) -> QString { throw std::runtime_error("test"); });
        QCOMPARE(failed.code, StorageError::WriteFailed);
        QCOMPARE(bytes(dir.filePath("A.md")), "[[A]]");
        const auto malformed = QByteArray::fromHex("fffffe");
        QVERIFY(write(dir.filePath("Z.md"), malformed));
        const auto result = store.renameNote(n, "B", [](QString s){ return s.replace("[[A]]", "[[B]]"); });
        QCOMPARE(result.code, StorageError::ReadFailed);
        QCOMPARE(bytes(dir.filePath("A.md")), "[[A]]");
        QCOMPARE(bytes(dir.filePath("Z.md")), malformed);
        QVERIFY(!QFileInfo::exists(dir.filePath("B.md")));
    }

    void forgedTrashTokenCannotFollowDirectoryLink()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QDir base(dir.path());
        QVERIFY(base.mkpath("root/.trash"));
        QVERIFY(base.mkdir("outside"));
        QVERIFY(write(dir.filePath("outside/private.md"), "untouched"));
        const QString token = "1900000000000-0123456789abcdef0123456789abcdef";
        QVERIFY(directoryLink(dir.filePath("outside"), dir.filePath("root/.trash/" + token)));
        FileNoteStore store(dir.filePath("root"));
        const auto n = note("real", "original");
        QVERIFY(store.saveNote(n, SaveMode::CreateNew).ok());
        QVERIFY(store.moveToTrash(n).ok());
        const auto entries = store.listTrash();
        QVERIFY(entries.ok());
        QCOMPARE(entries.value.size(), 1);
        QCOMPARE(entries.value.first().id, "real");
        QCOMPARE(store.restoreNote(token).code, StorageError::ReadFailed);
        QVERIFY(!store.restoreNote("../outside").ok());
        QVERIFY(!QFileInfo::exists(dir.filePath("root/private.md")));
        QCOMPARE(bytes(dir.filePath("outside/private.md")), "untouched");
    }

    void rejectRedirectedTrash()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QDir base(dir.path());
        QVERIFY(base.mkdir("root"));
        QVERIFY(base.mkdir("outside"));
        QVERIFY(directoryLink(dir.filePath("outside"), dir.filePath("root/.trash")));
        FileNoteStore store(dir.filePath("root"));
        const auto n = note("课程", "original");
        QVERIFY(store.saveNote(n, SaveMode::CreateNew).ok());
        QVERIFY(!store.moveToTrash(n).ok());
        QVERIFY(!store.listTrash().ok());
        QCOMPARE(store.loadNote(n.id).value.markdown, "original");
        QVERIFY(QDir(dir.filePath("outside")).isEmpty());
    }
};

QTEST_GUILESS_MAIN(NoteManagementTests)
#include "NoteManagementTests.moc"
