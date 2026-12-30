#include "BacklinksPanel.h"
#include "FileAttachmentStore.h"
#include "FileNoteStore.h"
#include "ForceDirectedLayout.h"
#include "GraphView.h"
#include "MainWindow.h"
#include "NoteGraphBuilder.h"
#include "SqliteSearchIndex.h"
#include "noteditorpanel.h"

#include <QContextMenuEvent>
#include <QDirIterator>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTimer>
#include <QtTest>
#include <functional>

namespace {
const QString intro = QStringLiteral("Qt入门");
const QString loop = QStringLiteral("事件循环");
const QString signalNote = QStringLiteral("信号槽");
const QString card = QStringLiteral("资料卡");
const QString renamed = QStringLiteral("调度机制");
const QString uniqueBodyText = QStringLiteral("分发事件");

bool copyNotes(const QTemporaryDir& temp)
{
    if (!temp.isValid()) return false;
    const QDir root(QDir("tests/fixtures/sprint3/library").absolutePath());
    QDirIterator it(root.absolutePath(), QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const auto file = it.next();
        const auto dest = temp.filePath(root.relativeFilePath(file));
        if (!QDir().mkpath(QFileInfo(dest).path()) || !QFile::copy(file, dest)) return false;
    }
    return QDir(temp.path()).entryList({"*.md"}, QDir::Files).size() == 4;
}

struct Session {
    p3::FileNoteStore store;
    p3::FileAttachmentStore files;
    p3::NoteGraphBuilder builder;
    p3::ForceDirectedLayout layout;
    p3::SqliteSearchIndex index;
    MainWindow window;
    QListWidget* notes = window.findChild<QListWidget*>("noteList");
    QListWidget* results = window.findChild<QListWidget*>("searchResults");
    NoteEditorPanel* panel = window.findChild<NoteEditorPanel*>();
    GraphView* graph = window.findChild<GraphView*>();
    BacklinksPanel* links = window.findChild<BacklinksPanel*>();
    QPushButton* trash = window.findChild<QPushButton*>("trashButton");

    explicit Session(const QTemporaryDir& dir)
        : store(dir.path()), files(dir.path()),
          window(store, dir.path(), {&index, &builder}, {&layout, &files})
    {
        window.show();
        QCoreApplication::processEvents();
    }

    void search(const QString& query)
    {
        auto* input = window.findChild<QLineEdit*>("searchInput");
        auto* tabs = window.findChild<QTabWidget*>("libraryTabs");
        tabs->setCurrentIndex(1);
        input->setText(query);
        QTest::keyClick(input, Qt::Key_Return);
        tabs->setCurrentIndex(0);
    }

    QString current() const
    {
        return notes->currentItem() ? notes->currentItem()->data(Qt::UserRole).toString() : QString{};
    }

    QStringList hits() const
    {
        QStringList ids;
        for (int i = 0; i < results->count(); ++i)
            ids.append(results->item(i)->data(Qt::UserRole).toString());
        return ids;
    }
};

// Each expected step dismisses one real popup. Schedule the next step *before*
// clicking, since e.g. the restore button can start another nested event loop.
using Step = std::function<bool(QWidget*)>;
class DialogDriver final : public QObject {
    QList<Step> steps;
    QString error;

    void poll()
    {
        QTimer::singleShot(5, this, &DialogDriver::poll);
        QWidget* active = QApplication::activePopupWidget();
        if (!active) active = QApplication::activeModalWidget();
        if (!active) return;
        if (!steps.isEmpty() && steps.takeFirst()(active)) return;
        if (error.isEmpty())
            error = QString("Unexpected popup: %1 %2").arg(active->metaObject()->className(), active->windowTitle());
        if (auto* dialog = qobject_cast<QDialog*>(active)) dialog->reject();
        else active->close();
    }

public:
    // Synchronous exec() menus and dialogs close before the trigger returns.
    QString run(QList<Step> expected, const std::function<void()>& trigger)
    {
        steps = std::move(expected);
        QTimer::singleShot(0, this, &DialogDriver::poll);
        trigger();
        if (!error.isEmpty()) return error;
        if (!steps.isEmpty()) return QString("Missing %1 expected popup(s)").arg(steps.size());
        return {};
    }
};

bool capture(QWidget* widget, const QString& name)
{
    const auto directory = qEnvironmentVariable("P3_CAPTURE_DIR");
    return directory.isEmpty() || name.isEmpty() ||
           (QDir().mkpath(directory) && widget->grab().save(QDir(directory).filePath(name + ".png")));
}

Step inputTitle(const QString& text, const QString& picture = {})
{
    return [text, picture](QWidget* widget) {
        auto* dialog = qobject_cast<QInputDialog*>(widget);
        if (!dialog) return false;
        dialog->setTextValue(text);
        if (!capture(dialog, picture)) return false;
        dialog->accept();
        return true;
    };
}

Step message(QMessageBox::StandardButton choice, const QString& expected = {}, const QString& picture = {})
{
    return [choice, expected, picture](QWidget* widget) {
        auto* box = qobject_cast<QMessageBox*>(widget);
        if (!box || !box->button(choice)) return false;
        const auto content = box->text() + box->informativeText();
        if (!content.contains(expected)) {
            qWarning() << "Unexpected prompt" << content << "expected" << expected;
            return false;
        }
        if (!capture(box, picture)) return false;
        box->button(choice)->click();
        return true;
    };
}

Step leaveDraft(const QString& choice)
{
    return [choice](QWidget* widget) {
        auto* box = qobject_cast<QMessageBox*>(widget);
        if (!box || box->windowTitle() != "有未保存的修改") return false;
        for (auto* button : box->buttons()) {
            if (button->text() != choice) continue;
            button->click();
            return true;
        }
        return false;
    };
}

QString menuAction(Session& app, const QString& id, const QString& action, QList<Step> followups)
{
    const auto matching = app.notes->findItems(id, Qt::MatchExactly);
    if (matching.size() != 1) return "Missing note in list: " + id;
    app.notes->scrollToItem(matching.first());
    const auto point = app.notes->visualItemRect(matching.first()).center();
    followups.prepend([action](QWidget* popup) {
        auto* menu = qobject_cast<QMenu*>(popup);
        if (!menu) return false;
        for (auto* item : menu->actions()) {
            if (item->objectName() != action || !item->isEnabled()) continue;
            QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier, menu->actionGeometry(item).center());
            return true;
        }
        return false;
    });
    return DialogDriver{}.run(followups, [&] {
        auto* viewport = app.notes->viewport();
        QContextMenuEvent event(QContextMenuEvent::Mouse, point, viewport->mapToGlobal(point));
        QApplication::sendEvent(viewport, &event);
    });
}

QString restoreOnlyNote(Session& app, const QString& title, const QString& picture = {},
                        QList<Step> followups = {})
{
    if (!app.trash) return "Missing trash button";
    followups.prepend([title, picture](QWidget* popup) {
        auto* entries = popup->findChild<QListWidget*>("trashList");
        auto* button = popup->findChild<QPushButton*>("restoreButton");
        if (!entries || !button || entries->count() != 1 || !entries->item(0)->text().contains(title))
            return false;
        entries->setCurrentRow(0);
        if (!button->isEnabled() || !capture(popup, picture)) return false;
        button->click();
        return true;
    });
    return DialogDriver{}.run(followups, [&] { app.trash->click(); });
}
}

class NoteManagementTests final : public QObject {
    Q_OBJECT
private slots:
    void renameReferencedNoteAndRestart()
    {
        QTemporaryDir temp;
        QVERIFY(copyNotes(temp));
        {
            Session app(temp);
            app.window.openNote(intro);
            app.panel->refreshPreview();
            const auto original = app.panel->markdown();
            app.search(renamed);
            QVERIFY(app.hits().isEmpty());
            QCOMPARE(menuAction(app, loop, "renameNoteAction", {inputTitle(renamed, "07-rename")}), QString());
            QCOMPARE(app.current(), intro);
            QVERIFY(!app.store.loadNote(loop).ok());
            QVERIFY(app.store.loadNote(renamed).ok());
            QCOMPARE(app.panel->markdown(), QString(original).replace("[[事件循环]]", "[[调度机制]]"));
            QCOMPARE(app.store.loadNote(intro).value.markdown.count("[[调度机制]]"), 2);
            QCOMPARE(app.store.loadNote(signalNote).value.markdown.count("[[调度机制]]"), 1);
            QCOMPARE(app.hits(), (QStringList{renamed, intro, signalNote}));
            QCOMPARE(app.graph->displayedNodeCount(), 4);
            QCOMPARE(app.graph->displayedEdgeCount(), 3);
            QCOMPARE(app.graph->displayedMissingCount(), 1);
            QVERIFY(!app.panel->isPreviewPending());
            auto* preview = app.window.findChild<QTextBrowser*>("markdownPreview");
            auto cursor = preview->document()->find("[[调度机制]]");
            QVERIFY(!cursor.isNull());
            cursor.setPosition(cursor.selectionStart() + 1);
            const auto pos = preview->cursorRect(cursor).center();
            QVERIFY(!preview->anchorAt(pos).isEmpty());
            QTest::mouseClick(preview->viewport(), Qt::LeftButton, Qt::NoModifier, pos);
            QCOMPARE(app.current(), renamed);
            QCOMPARE(app.links->sourceIds(), (QStringList{intro, signalNote}));

            // Renaming the open note must also retarget subsequent edits.
            QCOMPARE(menuAction(app, renamed, "renameNoteAction", {inputTitle("调度笔记")}), QString());
            QCOMPARE(app.current(), QString("调度笔记"));
            QCOMPARE(app.window.findChild<QLabel*>("panelTitle")->text(), QString("调度笔记"));
            QVERIFY(app.hits().isEmpty());
            app.window.findChild<QPlainTextEdit*>("noteEditor")->appendPlainText("持久化标记");
            app.window.findChild<QPushButton*>("saveNoteButton")->click();
            QVERIFY(app.window.close());
        }
        Session reopened(temp);
        reopened.window.openNote("调度笔记");
        QVERIFY(reopened.panel->markdown().contains("持久化标记"));
        QCOMPARE(reopened.links->sourceIds(), (QStringList{intro, signalNote}));
        QCOMPARE(reopened.graph->displayedEdgeCount(), 3);
        reopened.search("调度笔记");
        QCOMPARE(reopened.hits(), (QStringList{"调度笔记", intro, signalNote}));
    }

    void deleteCountsDistinctOtherSourcesAndRestoreAfterRestart()
    {
        QTemporaryDir temp;
        QVERIFY(copyNotes(temp));
        const auto self = QStringLiteral("# 事件循环\n\n分发事件，参见 [[事件循环]]。");
        {
            p3::FileNoteStore seed(temp.path());
            QVERIFY(seed.saveNote({loop, loop, self}, p3::SaveMode::UpdateExisting).ok());
        }
        {
            Session app(temp);
            app.window.openNote(loop);
            app.search(uniqueBodyText);
            QCOMPARE(app.hits(), QStringList{loop});
            QCOMPARE(app.graph->displayedEdgeCount(), 4);
            QCOMPARE(menuAction(app, loop, "deleteNoteAction",
                                {message(QMessageBox::Cancel, "2 篇")}), QString());
            QCOMPARE(app.notes->count(), 4);
            QCOMPARE(app.current(), loop);
            QCOMPARE(app.panel->markdown(), self);
            QCOMPARE(menuAction(app, loop, "deleteNoteAction",
                                {message(QMessageBox::Yes, "2 篇")}), QString());
            QCOMPARE(app.notes->count(), 3);
            QVERIFY(!app.store.loadNote(loop).ok());
            QVERIFY(app.hits().isEmpty());
            QCOMPARE(app.graph->displayedNodeCount(), 3);
            QCOMPARE(app.graph->displayedEdgeCount(), 1);
            QCOMPARE(app.graph->displayedMissingCount(), 3);
            QCOMPARE(app.store.loadNote(intro).value.markdown.count("[[事件循环]]"), 2);
            QVERIFY(app.window.close());
        }
        {
            Session app(temp);
            app.search(uniqueBodyText);
            QVERIFY(app.hits().isEmpty());
            QCOMPARE(restoreOnlyNote(app, loop), QString());
            QCOMPARE(app.current(), loop);
            QCOMPARE(app.panel->markdown(), self);
            QCOMPARE(app.hits(), QStringList{loop});
            QCOMPARE(app.graph->displayedNodeCount(), 4);
            QCOMPARE(app.graph->displayedEdgeCount(), 4);
            QCOMPARE(app.graph->displayedMissingCount(), 1);
            QVERIFY(app.links->sourceIds().contains(intro));
            QVERIFY(app.links->sourceIds().contains(signalNote));
            QVERIFY(app.window.close());
        }
        Session reopened(temp);
        QCOMPARE(reopened.notes->count(), 4);
        QCOMPARE(reopened.store.loadNote(loop).value.markdown, self);
        QCOMPARE(reopened.graph->displayedEdgeCount(), 4);
    }

    void existingNameAndUnsavedDraftAreProtected()
    {
        QTemporaryDir temp;
        QVERIFY(copyNotes(temp));
        Session app(temp);
        app.window.openNote(intro);
        const auto saved = app.panel->markdown();
        const auto other = app.store.loadNote(loop).value.markdown;
        QCOMPARE(menuAction(app, loop, "renameNoteAction",
                            {inputTitle("qt入门"), message(QMessageBox::Ok)}), QString());
        QCOMPARE(app.store.loadNote(loop).value.markdown, other);
        QCOMPARE(app.panel->markdown(), saved);
        QCOMPARE(app.notes->count(), 4);
        auto* editor = app.window.findChild<QPlainTextEdit*>("noteEditor");
        editor->appendPlainText("尚未保存");
        const auto draft = app.panel->markdown();
        for (const auto action : {"renameNoteAction", "deleteNoteAction"}) {
            QCOMPARE(menuAction(app, loop, action, {leaveDraft("取消")}), QString());
            QCOMPARE(app.current(), intro);
            QCOMPARE(app.panel->markdown(), draft);
            QCOMPARE(app.store.loadNote(loop).value.markdown, other);
            QVERIFY(!app.store.loadNote(intro).value.markdown.contains("尚未保存"));
        }
        QCOMPARE(menuAction(app, loop, "renameNoteAction",
                            {leaveDraft("保存"), inputTitle(renamed)}), QString());
        QVERIFY(app.panel->markdown().contains("尚未保存"));
        QCOMPARE(app.store.loadNote(intro).value.markdown.count("[[调度机制]]"), 2);
        QVERIFY(app.store.loadNote(intro).value.markdown.contains("尚未保存"));
    }

    void restoreAndPreventOverwriteOfReusedTitle()
    {
        QTemporaryDir temp;
        QVERIFY(copyNotes(temp));
        Session app(temp);
        app.window.openNote(loop);
        const auto original = app.panel->markdown();
        QCOMPARE(menuAction(app, loop, "deleteNoteAction",
                            {message(QMessageBox::Yes, "2 篇", "05-delete")}), QString());
        QCOMPARE(restoreOnlyNote(app, loop, "06-restore"), QString());
        QCOMPARE(app.panel->markdown(), original);
        QCOMPARE(app.links->sourceIds(), (QStringList{intro, signalNote}));
        QCOMPARE(menuAction(app, loop, "deleteNoteAction",
                            {message(QMessageBox::Yes, "2 篇")}), QString());
        QCOMPARE(DialogDriver{}.run({inputTitle(loop)}, [&] {
            app.window.findChild<QPushButton*>("newNoteButton")->click();
        }), QString());
        auto* editor = app.window.findChild<QPlainTextEdit*>("noteEditor");
        editor->setPlainText("同名新正文");
        app.window.findChild<QPushButton*>("saveNoteButton")->click();
        QCOMPARE(restoreOnlyNote(app, loop, {}, {message(QMessageBox::Ok)}), QString());
        QCOMPARE(app.store.loadNote(loop).value.markdown, QString("同名新正文"));
        QCOMPARE(app.store.listTrash().value.size(), 1);
        QCOMPARE(menuAction(app, loop, "renameNoteAction", {inputTitle("另存正文")}), QString());
        QCOMPARE(restoreOnlyNote(app, loop), QString());
        QCOMPARE(app.panel->markdown(), original);
        QCOMPARE(app.store.loadNote("另存正文").value.markdown, QString("同名新正文"));
    }

    void keyboardCommandsAreScopedToTheList()
    {
        QTemporaryDir temp;
        QVERIFY(copyNotes(temp));
        Session app(temp);
        app.window.activateWindow();
        QTRY_VERIFY_WITH_TIMEOUT(app.window.isActiveWindow(), 1500);
        app.window.openNote(loop);
        auto* editor = app.window.findChild<QPlainTextEdit*>("noteEditor");
        editor->setFocus();
        editor->moveCursor(QTextCursor::Start);
        const auto saved = editor->toPlainText();
        QVERIFY(saved.startsWith('#'));
        QCOMPARE(DialogDriver{}.run({}, [&] { QTest::keyClick(editor, Qt::Key_Delete); }), QString());
        QCOMPARE(editor->toPlainText(), saved.mid(1));
        QCOMPARE(app.notes->count(), 4);

        // Send the two real button events, separately from the OS context-menu
        // event used by menuAction. Neither should switch to a different note.
        const auto other = app.notes->findItems(intro, Qt::MatchExactly);
        QCOMPARE(other.size(), 1);
        const auto pos = app.notes->visualItemRect(other.first()).center();
        QCOMPARE(DialogDriver{}.run({}, [&] {
            QTest::mousePress(app.notes->viewport(), Qt::RightButton, Qt::NoModifier, pos);
            QTest::mouseRelease(app.notes->viewport(), Qt::RightButton, Qt::NoModifier, pos);
        }), QString());
        QCOMPARE(app.current(), loop);
        QCOMPARE(app.panel->markdown(), saved.mid(1));
        QCOMPARE(app.store.loadNote(loop).value.markdown, saved);

        editor->undo();
        QCOMPARE(editor->toPlainText(), saved);
        app.notes->setFocus();
        QTRY_VERIFY_WITH_TIMEOUT(app.notes->hasFocus(), 1500);
        QCOMPARE(DialogDriver{}.run({inputTitle(renamed)}, [&] {
            QTest::keyClick(app.notes, Qt::Key_F2);
        }), QString());
        QCOMPARE(app.current(), renamed);
        QVERIFY(app.store.loadNote(renamed).ok());
        // The offscreen plugin does not automatically reactivate the owner
        // after the modal rename prompt closes. Refocus before testing Delete.
        QCoreApplication::processEvents();
        app.window.activateWindow();
        QTRY_VERIFY_WITH_TIMEOUT(app.window.isActiveWindow(), 1500);
        app.notes->setFocus();
        QTRY_VERIFY_WITH_TIMEOUT(app.notes->hasFocus(), 1500);
        QCOMPARE(DialogDriver{}.run({message(QMessageBox::Yes, "2 篇")}, [&] {
            QTest::keyClick(app.notes, Qt::Key_Delete);
        }), QString());
        QCOMPARE(app.notes->count(), 3);
        QVERIFY(!app.store.loadNote(renamed).ok());
        QCOMPARE(app.store.listTrash().value.size(), 1);
    }

    void lastNoteLeavesWelcomeAndCanBeRestored()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        p3::FileNoteStore seed(temp.path());
        QVERIFY(seed.saveNote({card, card, "唯一正文"}, p3::SaveMode::CreateNew).ok());
        Session app(temp);
        app.window.openNote(card);
        QCOMPARE(menuAction(app, card, "deleteNoteAction", {message(QMessageBox::Yes)}), QString());
        QCOMPARE(app.notes->count(), 0);
        QCOMPARE(app.graph->displayedNodeCount(), 0);
        QCOMPARE(app.index.indexedNoteCount(), 0);
        auto* workspace = app.window.findChild<QTabWidget*>("noteWorkspace");
        QCOMPARE(workspace->currentWidget()->objectName(), QString("startPage"));
        QVERIFY(!app.window.findChild<QPushButton*>("saveNoteButton")->isEnabled());
        QCOMPARE(restoreOnlyNote(app, card), QString());
        QCOMPARE(app.current(), card);
        QCOMPARE(app.panel->markdown(), QString("唯一正文"));
        QCOMPARE(app.graph->displayedNodeCount(), 1);
        QVERIFY(app.window.findChild<QPushButton*>("saveNoteButton")->isEnabled());
    }
};

QTEST_MAIN(NoteManagementTests)
#include "NoteManagementTests.moc"
