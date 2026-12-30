#include "Client.h"
#include "MainWindow.h"
#include "ForceDirectedLayout.h"
#include <QtTest>
#include <QApplication>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QMessageBox>
#include <QLabel>
#include <QTemporaryDir>

using namespace p3;
class BackendTests final : public QObject {
    Q_OBJECT
    static bool seed(QTemporaryDir& dir) {
        QDir fixtures("tests/fixtures/sprint3/library");
        for (auto name:fixtures.entryList({"*.md"},QDir::Files))
            if (!QFile::copy(fixtures.filePath(name),dir.filePath(name))) return false;
        return dir.isValid() && QDir(dir.path()).entryList({"*.md"},QDir::Files).size()==4;
    }
private slots:
    void windowServiceDiskAndIndex() {
        QTemporaryDir dir;
        QVERIFY(seed(dir));
        Client client(dir.path());
        QVERIFY2(client.connectService(),qPrintable(client.errorMessage()));
        QVERIFY(client.serverPid()>0 && client.serverPid()!=QCoreApplication::applicationPid());
        ForceDirectedLayout layout;
        MainWindow window(client,dir.path(),{}, {&layout,&client});
        window.show();
        window.openNote("Qt入门");
        auto* editor=window.findChild<QPlainTextEdit*>("noteEditor");
        auto* save=window.findChild<QPushButton*>("saveNoteButton");
        auto* button=window.findChild<QPushButton*>("backendButton");
        QVERIFY(editor && save && button);
        const auto capture=qEnvironmentVariable("P3_SERVICE_CAPTURE");
        editor->appendPlainText("独立进程联动 [[资料卡]]");
        QVERIFY(client.query("独立进程联动").value.isEmpty());
        save->click();
        QFile file(dir.filePath("Qt入门.md"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(file.readAll()).contains("独立进程联动"));
        QCOMPARE(client.query("独立进程联动").value.size(),1);
        QCOMPARE(client.inspect()["edges"].toInt(),4);
        const auto check=client.checkSql(true);
        QVERIFY2(check.ok(),qPrintable(check.report()));
        QVERIFY(check.drivers.contains("QSQLITE") && check.indexResult.contains("4 篇"));
        QCoreApplication::processEvents();
        if (!capture.isEmpty()) QVERIFY(window.grab().save(capture+"/window.png"));
        bool shown=false;
        QTimer::singleShot(150,&window,[&] {
            auto* dialog=window.findChild<QDialog*>("backendDialog");
            if (!dialog) return;
            const auto* table=dialog->findChild<QTableWidget*>("backendHistory");
            const auto* ids=dialog->findChild<QLabel*>("processIds");
            shown=table && ids && ids->text().contains(QString::number(client.serverPid()))
                && !table->findItems("update",Qt::MatchContains).isEmpty()
                && !table->findItems("search",Qt::MatchContains).isEmpty();
            if (!capture.isEmpty()) shown=dialog->grab().save(capture+"/server.png") && shown;
            dialog->accept();
        });
        button->click();
        QVERIFY(shown);
    }
    void disconnectReconnectWithDraft() {
        QTemporaryDir dir;
        QVERIFY(seed(dir));
        Client client(dir.path());
        QVERIFY(client.connectService());
        MainWindow window(client,dir.path(),{}, {nullptr,&client});
        window.show();
        window.openNote("Qt入门");
        auto* text=window.findChild<QPlainTextEdit*>("noteEditor");
        auto* state=window.findChild<QPushButton*>("backendButton");
        QVERIFY(text && state);
        text->appendPlainText("重连后保存");
        QTimer::singleShot(80,&window,[&] {
            auto* detach=window.findChild<QPushButton*>("disconnectService");
            if (detach) detach->click();
            else if (auto* dlg=window.findChild<QDialog*>("backendDialog")) dlg->reject();
        });
        state->click();
        QVERIFY(!client.online());
        QVERIFY(!client.query("队列").ok());
        state->click();
        QVERIFY(client.online());
        QVERIFY(text->toPlainText().contains("重连后保存"));
        QVERIFY(client.query("重连后保存").value.isEmpty());
        window.findChild<QPushButton*>("saveNoteButton")->click();
        QCOMPARE(client.query("重连后保存").value.size(),1);
    }
    void mutationsAndAttachments() {
        QTemporaryDir dir;
        QVERIFY(seed(dir));
        Client c(dir.path());
        QVERIFY(c.connectService());
        SavedNoteSnapshot snap;
        QVERIFY(snap.refresh(c).ok());
        QCOMPARE(snap.graph().edges.size(),3);
        auto note=c.loadNote("事件循环").value;
        QVERIFY(c.moveToTrash(note).ok());
        QVERIFY(snap.refresh(c).ok());
        QCOMPARE(snap.graph().nodes.size(),3);
        QCOMPARE(snap.graph().edges.size(),1);
        QVERIFY(c.checkSql(true).indexResult.contains("3 篇"));
        auto rows=c.listTrash();
        QCOMPARE(rows.value.size(),1);
        QVERIFY(c.restoreNote(rows.value.front().token).ok());
        QVERIFY(snap.refresh(c).ok());
        QCOMPARE(snap.graph().nodes.size(),4);
        QVERIFY(c.checkSql(true).indexResult.contains("4 篇"));
        QVERIFY(c.renameNote(note,"调度机制",{}).ok());
        QCOMPARE(c.loadNote("Qt入门").value.markdown.count("[[调度机制]]"),2);
        QCOMPARE(c.query("调度机制").value.size(),3);
        auto a=c.importFile("tests/fixtures/sprint3/input/图谱 样例.png");
        QVERIFY2(a.ok(),qPrintable(a.status.message));
        QVERIFY(QFileInfo::exists(c.resolve(a.value).value));
        QVERIFY(!c.resolve("../outside.png").ok());
        QVERIFY(!c.saveNote({"../outside","../outside","text"},SaveMode::CreateNew).ok());
    }
    void conflictAndRestart() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString body=QString("中文\n\"换行\" 🐱").repeated(18000);
        {
            Client c(dir.path());
            QVERIFY(c.connectService());
            QVERIFY(c.saveNote({"课堂","课堂",body},SaveMode::CreateNew).ok());
            QCOMPARE(c.loadNote("课堂").value.markdown,body);
            QVERIFY(!c.updateNote({"课堂","课堂","冲突"},"过期正文").ok());
            QCOMPARE(c.loadNote("课堂").value.markdown,body);
        }
        Client c(dir.path());
        QVERIFY(c.connectService());
        QCOMPARE(c.loadNote("课堂").value.markdown,body);
        QVERIFY(c.checkSql(true).indexResult.contains("1 篇"));
    }
    void standaloneAndDisconnect() {
        QTemporaryDir dir;
        QVERIFY(seed(dir));
        QProcess server;
        server.start(QCoreApplication::applicationDirPath()+"/P3Server",{"--library",dir.path()});
        QVERIFY(server.waitForReadyRead(5000));
        const auto endpoint=QString::fromLatin1(server.readLine().trimmed());
        QVERIFY(endpoint.startsWith("p3-"));
        {
            Client first({},endpoint);
            QVERIFY2(first.connectService(),qPrintable(first.errorMessage()));
            QCOMPARE(first.serverPid(),server.processId());
            QCOMPARE(first.listNotes().value.size(),4);
        }
        QTest::qWait(150);
        QCOMPARE(server.state(),QProcess::Running);
        Client c({},endpoint);
        QVERIFY2(c.connectService(),qPrintable(c.errorMessage()));
        MainWindow window(c,c.library(),{}, {nullptr,&c});
        window.show();
        window.openNote("Qt入门");
        auto* editor=window.findChild<QPlainTextEdit*>("noteEditor");
        QVERIFY(editor);
        editor->appendPlainText("断线草稿");
        server.kill();
        QVERIFY(server.waitForFinished(5000));
        QTRY_VERIFY(!c.online());
        QTimer::singleShot(120,&window,[] {
            if (auto* m=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) m->accept();
        });
        window.findChild<QPushButton*>("saveNoteButton")->click();
        QVERIFY(editor->toPlainText().contains("断线草稿"));
        QFile f(dir.filePath("Qt入门.md"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(!QString::fromUtf8(f.readAll()).contains("断线草稿"));
    }
};

QTEST_MAIN(BackendTests)
#include "BackendTests.moc"
