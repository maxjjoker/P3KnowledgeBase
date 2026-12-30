#include "FileNoteStore.h"
#include "MainWindow.h"
#include "NoteGraphBuilder.h"
#include "SqliteSearchIndex.h"
#include <QApplication>
#include <QDialog>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSqlDatabase>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

class SqlCheckTests final : public QObject {
    Q_OBJECT
private slots:
    void doesNotChangeLiveSearch()
    {
        p3::SqliteSearchIndex index;
        QVERIFY(index.rebuild({}).ok());
        const auto before = QSqlDatabase::connectionNames();
        const auto empty = index.checkSql(true);
        QVERIFY2(empty.ok(), qPrintable(empty.report()));
        QVERIFY(empty.indexResult.contains("0 篇"));
        QVERIFY(empty.rowResult.contains("知识库自检"));
        QVERIFY(empty.drivers.contains("QSQLITE"));
        QVERIFY(!empty.version.isEmpty());
        QVERIFY(empty.fileResult.contains("p3-check.sqlite"));
        QVERIFY(!index.checkSql(false).ok());
        QVERIFY(index.rebuild({{"新建标题", "新建标题", "队列"}}).ok());
        const auto live = index.checkSql(true);
        QVERIFY(live.ok());
        QVERIFY(live.indexResult.contains("新建标题"));
        QCOMPARE(index.search("队列").value.size(), 1);
        QVERIFY(index.search("知识库自检").value.isEmpty());
        QCOMPARE(QSqlDatabase::connectionNames(), before);
    }
    void checkFromWindow()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        p3::FileNoteStore store(dir.path());
        QDir fixture("tests/fixtures/sprint3/library");
        for (const auto& f : fixture.entryList({"*.md"}, QDir::Files))
            QVERIFY(QFile::copy(fixture.filePath(f), dir.filePath(f)));
        p3::SqliteSearchIndex index;
        p3::NoteGraphBuilder graph;
        MainWindow window(store, dir.path(), {&index,&graph});
        window.show();
        window.openNote("Qt入门");
        auto* body = window.findChild<QPlainTextEdit*>("noteEditor");
        body->appendPlainText("未经保存的草稿");
        auto* button = window.findChild<QPushButton*>("sqlCheckButton");
        QVERIFY(button && button->isVisible());
        bool verified = false;
        QTimer::singleShot(100, &window, [&] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dialog) return;
            const auto label = [dialog](const char* key) {
                const auto* l = dialog->findChild<QLabel*>(key);
                return l ? l->text() : QString{};
            };
            const auto path = qEnvironmentVariable("P3_SQL_CAPTURE");
            auto* retry = dialog->findChild<QPushButton*>("sqlRetry");
            if (retry) retry->click();
            verified = retry && label("driverOutput").contains("QSQLITE")
                && label("sqlStatus") == "检查通过" && label("liveIndex").contains("4 篇")
                && label("checkRead").contains("读回 1 行");
            if (!path.isEmpty()) verified = dialog->grab().save(path) && verified;
            dialog->accept();
        });
        button->click();
        QVERIFY(verified);
        QVERIFY(body->toPlainText().contains("未经保存的草稿"));
        QVERIFY(!store.loadNote("Qt入门").value.markdown.contains("未经保存的草稿"));
        QCOMPARE(store.listNotes().value.size(), 4);
    }
};

QTEST_MAIN(SqlCheckTests)
#include "SqlCheckTests.moc"
