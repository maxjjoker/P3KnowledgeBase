#include "BacklinksPanel.h"
#include "FileNoteStore.h"
#include "FileAttachmentStore.h"
#include "ForceDirectedLayout.h"
#include "GraphView.h"
#include "MainWindow.h"
#include "NoteGraphBuilder.h"
#include "SqliteSearchIndex.h"
#include "noteditorpanel.h"

#include <QDirIterator>
#include <QLabel>
#include <QInputDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStatusBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTimer>
#include <QtTest>

namespace {
const QString fixture = QStringLiteral("tests/fixtures/sprint3/library");
const QString image = QFileInfo(QStringLiteral("tests/fixtures/sprint3/input/图谱 样例.png")).absoluteFilePath();
const QString intro = QStringLiteral("Qt入门");
const QString card = QStringLiteral("资料卡");
const QString loop = QStringLiteral("事件循环");
const QString keyword = QStringLiteral("队列");

bool copyLibrary(const QString& from, const QString& to)
{
    const QDir root(QDir(from).absolutePath());
    QDirIterator it(root.absolutePath(), QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const auto file = it.next();
        const auto dest = QDir(to).filePath(root.relativeFilePath(file));
        if (!QDir().mkpath(QFileInfo(dest).path()) || !QFile::copy(file, dest)) return false;
    }
    return QFileInfo::exists(QDir(to).filePath("资料卡.md"));
}

void clickAttachment(QTextBrowser* preview)
{
    // A note may mention the word before the actual link.
    QTextCursor cursor(preview->document());
    do {
        cursor = preview->document()->find(QStringLiteral("附件"), cursor);
    } while (!cursor.isNull() && !p3::isAttachmentPath(cursor.charFormat().anchorHref()));
    QVERIFY(!cursor.isNull());
    cursor.setPosition(cursor.selectionStart() + 1);
    QVERIFY(cursor.charFormat().isAnchor());
    preview->setTextCursor(cursor);
    preview->ensureCursorVisible();
    const auto p = preview->cursorRect(cursor).center();
    QVERIFY(!preview->anchorAt(p).isEmpty());
    QTest::mouseClick(preview->viewport(), Qt::LeftButton, Qt::NoModifier, p);
}

void handleMessage(const QString& title, const QString& button = {})
{
    QTimer::singleShot(0, [title, button] {
        auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        QVERIFY(box);
        const auto actual = box->windowTitle();
        for (auto* b : box->buttons()) {
            if (button.isEmpty() || b->text() == button) {
                b->click();
                QCOMPARE(actual, title);
                return;
            }
        }
        box->reject();
        QFAIL("Button not found");
    });
}

void capture(MainWindow& window, const QString& name)
{
    const auto directory = qEnvironmentVariable("P3_CAPTURE_DIR");
    if (directory.isEmpty()) return;
    QCoreApplication::processEvents();
    QVERIFY(QDir().mkpath(directory));
    QVERIFY(window.grab().save(QDir(directory).filePath(name + ".png")));
}
}

class Sprint3Tests final : public QObject {
    Q_OBJECT
private slots:
    void attachmentEntry()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid() && copyLibrary(fixture, temp.path()));
        p3::FileNoteStore store(temp.path());
        p3::NoteGraphBuilder graph;
        p3::SqliteSearchIndex index;
        MainWindow window(store, temp.path(), {&index, &graph});
        auto* button = window.findChild<QPushButton*>("importAttachmentButton");
        QVERIFY(button);
        QVERIFY(!button->isEnabled());
        window.openNote(card);
        QCOMPARE(window.findChild<GraphView*>()->displayedNodeCount(), 4);
    }
    void fullWorkflowAndRelocation()
    {
        QTemporaryDir original, relocated;
        QVERIFY(original.isValid() && relocated.isValid());
        QVERIFY(copyLibrary(fixture, original.path()));
        const QString preloaded = QStringLiteral("attachments/0123456789abcdef0123456789abcdef.png");
        QString reference, saved;
        p3::NoteGraphBuilder builder;
        p3::ForceDirectedLayout layout;
        QList<QUrl> opened;
        auto launch = [&](const QUrl& url) { opened.append(url); return true; };
        {
            p3::FileNoteStore store(original.path());
            p3::SqliteSearchIndex index;
            p3::FileAttachmentStore attachments(original.path());
            QString selected;
            MainWindow window(store, original.path(), {&index, &builder},
                              {&layout, &attachments, [&] { return selected; }, launch});
            window.show();
            QCoreApplication::processEvents();
            auto* graph = window.findChild<GraphView*>();
            auto* tabs = window.findChild<QTabWidget*>("noteWorkspace");
            auto* sidebar = window.findChild<QTabWidget*>("libraryTabs");
            auto* editor = window.findChild<QPlainTextEdit*>("noteEditor");
            auto* panel = window.findChild<NoteEditorPanel*>();
            auto* preview = window.findChild<QTextBrowser*>("markdownPreview");
            auto* button = window.findChild<QPushButton*>("importAttachmentButton");
            auto* save = window.findChild<QPushButton*>("saveNoteButton");
            auto* input = window.findChild<QLineEdit*>("searchInput");
            auto* results = window.findChild<QListWidget*>("searchResults");
            auto* notes = window.findChild<QListWidget*>("noteList");
            QVERIFY(graph && tabs && sidebar && editor && panel && preview && button && save && input && results);
            QVERIFY(index.ftsAvailable());
            QCOMPARE(index.indexedNoteCount(), 4);
            sidebar->setCurrentIndex(1);
            input->setText(keyword);
            QTest::keyClick(input, Qt::Key_Return);
            QCOMPARE(results->count(), 1);
            QCOMPARE(results->item(0)->data(Qt::UserRole).toString(), intro);
            QCoreApplication::processEvents();
            QTest::mouseClick(results->viewport(), Qt::LeftButton, Qt::NoModifier,
                              results->visualItemRect(results->item(0)).center());
            QCOMPARE(notes->currentItem()->text(), intro);
            panel->refreshPreview();
            capture(window, "01-search");
            sidebar->setCurrentIndex(0);
            tabs->setCurrentWidget(graph);
            QCoreApplication::processEvents();
            QCOMPARE(graph->displayedNodeCount(), 4);
            QCOMPARE(graph->displayedEdgeCount(), 3);
            QCOMPARE(graph->displayedMissingCount(), 1);
            SavedNoteSnapshot snapshot({nullptr, &builder});
            QVERIFY(snapshot.refresh(store).ok());
            const auto positions = layout.layout(snapshot.graph());
            QCOMPARE(positions.size(), 4);
            for (const auto& n : snapshot.graph().nodes) {
                QCOMPARE(graph->nodePosition(n.id), positions.value(n.id));
                qInfo() << n.id.toUtf8().toPercentEncoding() << graph->nodePosition(n.id);
            }
            capture(window, "02-layout");
            QTest::mouseClick(graph->viewport(), Qt::LeftButton, Qt::NoModifier,
                              graph->mapFromScene(graph->nodePosition(card)));
            QCOMPARE(notes->currentItem()->text(), card);
            panel->refreshPreview();
            clickAttachment(preview);
            QCOMPARE(opened.size(), 1);
            QCOMPARE(opened.last(), QUrl::fromLocalFile(attachments.resolve(preloaded).value));

            window.openNote(intro);
            const auto initial = panel->markdown();
            editor->moveCursor(QTextCursor::End);
            button->click();
            QCOMPARE(panel->markdown(), initial);
            selected = image;
            button->click();
            saved = panel->markdown();
            QVERIFY(saved.startsWith(initial));
            const auto match = QRegularExpression(QStringLiteral(R"(\[附件\]\((attachments/[0-9a-f]{32}\.png)\))")).match(saved);
            QVERIFY(match.hasMatch());
            reference = match.captured(1);
            QVERIFY(reference != preloaded);
            QVERIFY(!saved.contains(selected));
            QVERIFY(!store.loadNote(intro).value.markdown.contains(reference));
            QVERIFY(index.search(reference).value.isEmpty());
            QVERIFY(panel->isPreviewPending());
            panel->refreshPreview();
            clickAttachment(preview);
            QCOMPARE(opened.size(), 2);
            QCOMPARE(opened.last(), QUrl::fromLocalFile(attachments.resolve(reference).value));
            save->click();
            QCOMPARE(index.search(reference).value.size(), 1);
            QCOMPARE(graph->displayedEdgeCount(), 3);
            capture(window, "03-attachment");
            QVERIFY(window.close());
        }
        QVERIFY(copyLibrary(original.path(), relocated.path()));
        {
            p3::FileNoteStore store(relocated.path());
            p3::FileAttachmentStore attachments(relocated.path());
            p3::SqliteSearchIndex index;
            MainWindow window(store, relocated.path(), {&index, &builder},
                              {&layout, &attachments, {}, launch});
            window.show();
            auto* graph = window.findChild<GraphView*>();
            auto* editor = window.findChild<QPlainTextEdit*>("noteEditor");
            auto* tabs = window.findChild<QTabWidget*>("noteWorkspace");
            auto* panel = window.findChild<NoteEditorPanel*>();
            auto* preview = window.findChild<QTextBrowser*>("markdownPreview");
            for (const auto& id : {card, intro}) {
                window.openNote(id);
                panel->refreshPreview();
                clickAttachment(preview);
                const QString ref = id == card ? preloaded : reference;
                QCOMPARE(QFileInfo(opened.last().toLocalFile()).canonicalFilePath(),
                         QFileInfo(relocated.filePath(ref)).canonicalFilePath());
            }
            QCOMPARE(opened.size(), 4);
            QCOMPARE(panel->markdown(), saved);
            saved.remove(keyword).remove(QStringLiteral("[[事件循环]]"));
            editor->setPlainText(saved);
            tabs->setCurrentWidget(graph);
            QCoreApplication::processEvents();
            handleMessage("有未保存的修改", "取消");
            QTest::mouseClick(graph->viewport(), Qt::LeftButton, Qt::NoModifier,
                              graph->mapFromScene(graph->nodePosition(card)));
            QCOMPARE(panel->markdown(), saved);
            QCOMPARE(index.search(keyword).value.size(), 1);
            QCOMPARE(graph->displayedEdgeCount(), 3);
            window.findChild<QPushButton*>("saveNoteButton")->click();
            QCOMPARE(index.search(keyword).value.size(), 0);
            QCOMPARE(graph->displayedNodeCount(), 4);
            QCOMPARE(graph->displayedEdgeCount(), 2);
            QCOMPARE(graph->displayedMissingCount(), 1);
            window.openNote(loop);
            QCOMPARE(window.findChild<BacklinksPanel*>()->sourceIds(), QStringList{"信号槽"});
            QVERIFY(window.close());
        }
        p3::FileNoteStore store(relocated.path());
        p3::SqliteSearchIndex index;
        p3::FileAttachmentStore attachments(relocated.path());
        MainWindow window(store, relocated.path(), {&index, &builder},
                          {&layout, &attachments, {}, launch});
        window.show();
        window.openNote(loop);
        QCOMPARE(window.findChild<BacklinksPanel*>()->sourceIds(), QStringList{"信号槽"});
        window.findChild<QTabWidget*>("libraryTabs")->setCurrentIndex(2);
        window.findChild<NoteEditorPanel*>()->refreshPreview();
        capture(window, "04-backlinks");
        window.openNote(intro);
        QCOMPARE(window.findChild<NoteEditorPanel*>()->markdown(), saved);
        QCOMPARE(index.search(keyword).value.size(), 0);
        QCOMPARE(window.findChild<GraphView*>()->displayedEdgeCount(), 2);
        window.findChild<NoteEditorPanel*>()->refreshPreview();
        clickAttachment(window.findChild<QTextBrowser*>("markdownPreview"));
        QCOMPARE(opened.size(), 5);
        qInfo() << "After relocation and restart: 0 queue hits, 2 edges, 1 backlink, 5 local URL calls";
    }

    void failedAttachmentActionsPreserveDraft()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid() && copyLibrary(fixture, temp.path()));
        p3::FileNoteStore store(temp.path());
        p3::FileAttachmentStore attachments(temp.path());
        int calls = 0;
        MainWindow window(store, temp.path(), {}, {nullptr, &attachments,
            [&] { return temp.filePath("missing.png"); },
            [&](const QUrl& url) { ++calls; return !url.isLocalFile(); }});
        window.show();
        window.openNote(card);
        auto* panel = window.findChild<NoteEditorPanel*>();
        auto* preview = window.findChild<QTextBrowser*>("markdownPreview");
        window.findChild<QPlainTextEdit*>("noteEditor")->appendPlainText("保留草稿");
        const auto draft = panel->markdown();
        handleMessage("导入附件失败");
        window.findChild<QPushButton*>("importAttachmentButton")->click();
        QCOMPARE(panel->markdown(), draft);
        panel->refreshPreview();
        handleMessage("打开附件失败");
        clickAttachment(preview);
        QCOMPARE(calls, 1);
        QVERIFY(QFile::rename(temp.filePath("attachments/0123456789abcdef0123456789abcdef.png"),
                              temp.filePath("hidden.png")));
        handleMessage("打开附件失败");
        clickAttachment(preview);
        QCOMPARE(calls, 1);
        QCOMPARE(panel->markdown(), draft);
        QVERIFY(!store.loadNote(card).value.markdown.contains("保留草稿"));
    }

    void changedFileKeepsBothVersions()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid() && copyLibrary(fixture, temp.path()));
        p3::FileNoteStore store(temp.path()), other(temp.path());
        MainWindow window(store, temp.path());
        window.show();
        window.openNote(intro);
        auto* editor = window.findChild<QPlainTextEdit*>("noteEditor");
        editor->setPlainText("窗口里的未保存草稿");
        QVERIFY(other.saveNote({intro, intro, "来自其他窗口的更新"}, p3::SaveMode::UpdateExisting).ok());
        handleMessage("保存笔记失败");
        window.findChild<QPushButton*>("saveNoteButton")->click();
        QCOMPARE(store.loadNote(intro).value.markdown, QString("来自其他窗口的更新"));
        QCOMPARE(editor->toPlainText(), QString("窗口里的未保存草稿"));
    }

    void readCatalogOnceAndRecover()
    {
        class MeasuredStore final : public p3::FileNoteStore {
        public:
            using FileNoteStore::FileNoteStore;
            mutable int lookups = 0;
            mutable bool removeAfterListing = false;
            p3::StorageResult<QList<p3::NoteSummary>> listNotes() const override
            {
                auto result = FileNoteStore::listNotes();
                if (removeAfterListing) {
                    const QDir dir(libraryDirPath());
                    QFile::rename(dir.filePath(card + ".md"), dir.filePath("backup.tmp"));
                }
                return result;
            }
            p3::StorageResult<p3::Note> loadNote(const p3::NoteId& id) const override
            {
                ++lookups;
                return FileNoteStore::loadNote(id);
            }
        };
        QTemporaryDir temp;
        QVERIFY(temp.isValid() && copyLibrary(fixture, temp.path()));
        MeasuredStore store(temp.path());
        SavedNoteSnapshot snapshot;
        QVERIFY(snapshot.refresh(store).ok());
        QCOMPARE(snapshot.notes().size(), 4);
        QCOMPARE(store.lookups, 0);
        QCOMPARE(store.loadNote("qt入门").value.id, intro);
        store.removeAfterListing = true;
        const auto status = snapshot.refresh(store);
        QVERIFY(!status.ok() && status.message.contains(card));
        QVERIFY(!snapshot.isCurrent());
        QCOMPARE(snapshot.notes().size(), 4);
        store.removeAfterListing = false;
        QVERIFY(snapshot.refresh(store).ok());
        QCOMPARE(snapshot.notes().size(), 3);
    }

    void shortcutsAndStableLayout()
    {
        class MeasuredLayout final : public p3::GraphLayout {
        public:
            mutable int calls = 0;
            p3::NodePositions layout(const p3::LinkGraph& graph) const override
            {
                ++calls;
                return p3::ForceDirectedLayout{}.layout(graph);
            }
        } layout;
        QTemporaryDir temp;
        QVERIFY(temp.isValid() && copyLibrary(fixture, temp.path()));
        p3::FileNoteStore store(temp.path());
        p3::NoteGraphBuilder builder;
        p3::SqliteSearchIndex index;
        p3::FileAttachmentStore attachments(temp.path());
        MainWindow window(store, temp.path(), {&index, &builder}, {&layout, &attachments});
        window.show();
        window.activateWindow();
        QTRY_VERIFY(window.isActiveWindow());
        window.openNote(intro);
        auto* editor = window.findChild<QPlainTextEdit*>("noteEditor");
        auto* panel = window.findChild<NoteEditorPanel*>();
        auto* graph = window.findChild<GraphView*>();
        auto* save = window.findChild<QPushButton*>("saveNoteButton");
        auto* tabs = window.findChild<QTabWidget*>("noteWorkspace");
        auto* sidebar = window.findChild<QTabWidget*>("libraryTabs");
        QCOMPARE(layout.calls, 1);
        tabs->setCurrentWidget(graph);
        QCoreApplication::processEvents();
        window.findChild<QPushButton*>("graphZoomIn")->click();
        const auto zoomed = graph->transform();
        tabs->setCurrentWidget(panel);
        editor->appendPlainText("保留视图");
        save->click();
        QCOMPARE(layout.calls, 1);
        tabs->setCurrentWidget(graph);
        QCoreApplication::processEvents();
        QCOMPARE(graph->transform(), zoomed);
        tabs->setCurrentWidget(panel);
        editor->setFocus();
        editor->appendPlainText("[[资料卡]]");
        QVERIFY(window.findChild<QLabel*>("panelSubtitle")->text().contains("未保存"));
        QTest::keyClick(editor, Qt::Key_Return, Qt::ControlModifier);
        QVERIFY(!panel->isPreviewPending());
        QTest::keyClick(editor, Qt::Key_S, Qt::ControlModifier);
        QCOMPARE(layout.calls, 2);
        QVERIFY(store.loadNote(intro).value.markdown.contains("[[资料卡]]"));
        QVERIFY(window.findChild<QLabel*>("panelSubtitle")->text().contains("已保存"));
        QTest::keyClick(editor, Qt::Key_K, Qt::ControlModifier);
        QCOMPARE(sidebar->currentIndex(), 1);
        QCOMPARE(graph->displayedEdgeCount(), 4);
        editor->appendPlainText("关闭时取消");
        handleMessage("有未保存的修改", "取消");
        QVERIFY(!window.close());
        QVERIFY(panel->markdown().endsWith("关闭时取消"));
    }

    void emptyLibraryAndDuplicateTitle()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        p3::FileNoteStore store(temp.path());
        MainWindow window(store, temp.path());
        window.show();
        capture(window, "00-welcome");
        auto create = [&] {
            QTimer::singleShot(0, [] {
                auto* dialog = qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
                QVERIFY(dialog);
                dialog->setTextValue(intro);
                dialog->accept();
            });
            window.findChild<QPushButton*>("newNoteButton")->click();
        };
        create();
        auto* editor = window.findChild<QPlainTextEdit*>("noteEditor");
        editor->setPlainText("新建的第一篇笔记");
        window.findChild<QPushButton*>("saveNoteButton")->click();
        QTimer::singleShot(0, [] {
            auto* dialog = qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            dialog->setTextValue("qt入门");
            handleMessage("新建笔记失败");
            dialog->accept();
        });
        window.findChild<QPushButton*>("newNoteButton")->click();
        QCOMPARE(store.listNotes().value.size(), 1);
        QCOMPARE(store.loadNote(intro).value.markdown, QString("新建的第一篇笔记"));
    }

};

QTEST_MAIN(Sprint3Tests)
#include "Sprint3Tests.moc"
