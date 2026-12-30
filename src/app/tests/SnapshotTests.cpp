#include "BacklinksPanel.h"
#include "FileNoteStore.h"
#include "GraphView.h"
#include "MainWindow.h"
#include "NoteGraphBuilder.h"
#include "SearchPanel.h"
#include "SqliteSearchIndex.h"
#include "noteditorpanel.h"

#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStatusBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTimer>
#include <QtTest>

namespace {

class RecordingSearch final : public p3::SearchIndex {
public:
    p3::StorageStatus rebuild(const QList<p3::Note>& notes) override
    {
        ++attempts;
        if (fail) {
            return {p3::StorageError::WriteFailed, QStringLiteral("模拟索引故障")};
        }
        received = notes;
        return {};
    }

    p3::StorageResult<QList<p3::SearchHit>> search(const QString& query) const override
    {
        queries.append(query);
        QList<p3::SearchHit> hits;
        for (const auto& note : received) {
            if (note.markdown.contains(query)) {
                hits.append({note.id, note.title, query});
            }
        }
        return {hits, {}};
    }

    int attempts = 0;
    bool fail = false;
    QList<p3::Note> received;
    mutable QStringList queries;
};

class RecordingGraph final : public p3::LinkGraphBuilder {
public:
    p3::LinkGraph build(const QList<p3::Note>& notes) const override
    {
        ++calls;
        received = notes;
        p3::LinkGraph graph;
        for (const auto& note : notes) {
            graph.nodes.append({note.id, note.title});
        }
        return graph;
    }

    mutable int calls = 0;
    mutable QList<p3::Note> received;
};

class FaultStore final : public p3::FileNoteStore {
public:
    using FileNoteStore::FileNoteStore;

    p3::StorageResult<QList<p3::NoteSummary>> listNotes() const override
    {
        if (failList) {
            return {{}, {p3::StorageError::ReadFailed, QStringLiteral("模拟目录故障")}};
        }
        return FileNoteStore::listNotes();
    }

    p3::StorageResult<p3::Note> loadListedNote(const p3::NoteSummary& entry) const override
    {
        if (entry.id == unreadable) {
            return {{}, {p3::StorageError::ReadFailed, QStringLiteral("模拟读取故障")}};
        }
        return FileNoteStore::loadListedNote(entry);
    }

    p3::StorageStatus updateNote(const p3::Note& note, const QString& expected) override
    {
        if (failWrite) {
            return {p3::StorageError::WriteFailed, QStringLiteral("模拟写入故障")};
        }
        return FileNoteStore::updateNote(note, expected);
    }

    QString unreadable;
    bool failList = false;
    bool failWrite = false;
};

struct Library {
    QTemporaryDir directory{QCoreApplication::applicationDirPath() + "/s2-05-XXXXXX"};
    FaultStore store{directory.path()};
    RecordingSearch search;
    RecordingGraph graph;

    bool copySamples()
    {
        const QDir source(QStringLiteral("tests/fixtures/sprint2"));
        const auto files = source.entryList({QStringLiteral("*.md")}, QDir::Files);
        if (!directory.isValid() || files.size() != 3) {
            return false;
        }
        for (const auto& name : files) {
            if (!QFile::copy(source.filePath(name), directory.filePath(name))) {
                return false;
            }
        }
        return true;
    }
};

void clickDialogButton(const QString& label)
{
    QTimer::singleShot(0, [label] {
        auto* dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        QVERIFY(dialog);
        for (auto* button : dialog->buttons()) {
            if (button->text() == label) {
                button->click();
                return;
            }
        }
        dialog->reject();
        QFAIL("Dialog button not found");
    });
}

void clickPreviewLink(QTextBrowser* preview, const QString& token)
{
    const int start = preview->toPlainText().indexOf(token);
    QVERIFY(start >= 0);
    QTextCursor cursor(preview->document());
    cursor.setPosition(start + 1);
    QVERIFY(cursor.charFormat().isAnchor());
    QTest::mouseClick(preview->viewport(), Qt::LeftButton, Qt::NoModifier,
                      preview->cursorRect(cursor).center());
}

} // namespace

class SnapshotTests : public QObject {
    Q_OBJECT

private slots:
    void emptyLibraryCreatePreviewAndSave()
    {
        Library lib;
        QVERIFY(lib.directory.isValid());
        MainWindow window(lib.store, lib.directory.path(), {&lib.search, &lib.graph});
        window.show();
        QCOMPARE(lib.search.attempts, 1);
        QCOMPARE(lib.graph.calls, 1);
        QVERIFY(lib.search.received.isEmpty() && lib.graph.received.isEmpty());

        QTimer::singleShot(0, [] {
            auto* dialog = qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            dialog->setTextValue(QStringLiteral(" Qt课堂 "));
            dialog->accept();
        });
        window.findChild<QPushButton*>("newNoteButton")->click();
        QCOMPARE(lib.search.attempts, 2);
        QCOMPARE(lib.graph.calls, 2);
        QCOMPARE(lib.search.received.size(), 1);
        QCOMPARE(lib.search.received.first().id, QStringLiteral("Qt课堂"));
        QVERIFY(lib.graph.received.first().markdown.isEmpty());

        const QString text = QStringLiteral("# 课程\n[[事件循环]]\n\n");
        window.findChild<QPlainTextEdit*>("noteEditor")->setPlainText(text);
        window.findChild<QPushButton*>("refreshPreviewButton")->click();
        QCOMPARE(lib.search.attempts, 2);
        QCOMPARE(lib.graph.calls, 2);
        auto* save = window.findChild<QPushButton*>("saveNoteButton");
        save->click();
        save->click();
        QCOMPARE(lib.search.attempts, 3);
        QCOMPARE(lib.graph.calls, 3);
        QCOMPARE(lib.search.received.first().markdown, text);
        QCOMPARE(lib.graph.received.first().markdown, text);
    }

    void threeNotesUseCanonicalIdsAndIdenticalBodies()
    {
        Library lib;
        QVERIFY(lib.copySamples());
        SavedNoteSnapshot snapshot({&lib.search, &lib.graph});
        QVERIFY(snapshot.refresh(lib.store).ok());
        QVERIFY(snapshot.isCurrent());
        QCOMPARE(snapshot.notes().size(), 3);
        QCOMPARE(snapshot.graph().nodes.size(), 3);
        QCOMPARE(lib.search.received.size(), 3);
        QCOMPARE(lib.graph.received.size(), 3);
        const QStringList ids = {QStringLiteral("Qt入门"), QStringLiteral("事件循环"), QStringLiteral("信号槽")};
        for (int i = 0; i < ids.size(); ++i) {
            const auto& note = snapshot.notes().at(i);
            QCOMPARE(note.id, ids.at(i));
            QCOMPARE(lib.search.received.at(i).id, note.id);
            QCOMPARE(lib.graph.received.at(i).id, note.id);
            QFile file(lib.directory.filePath(note.id + ".md"));
            QVERIFY(file.open(QIODevice::ReadOnly));
            QCOMPARE(note.markdown, QString::fromUtf8(file.readAll()));
            QCOMPARE(lib.search.received.at(i).markdown, note.markdown);
            QCOMPARE(lib.graph.received.at(i).markdown, note.markdown);
        }
    }

    void realGraphFollowsSavedNotes()
    {
        Library lib;
        QVERIFY(lib.copySamples());
        const p3::NoteGraphBuilder builder;
        SavedNoteSnapshot snapshot({nullptr, &builder});
        QVERIFY(snapshot.refresh(lib.store).ok());
        QCOMPARE(snapshot.graph().nodes.size(), 3);
        QCOMPARE(snapshot.graph().edges.size(), 3);
        QCOMPARE(snapshot.graph().missing.size(), 1);
        QCOMPARE(snapshot.graph().missing.first().targetTitle, QStringLiteral("待补笔记"));

        auto note = lib.store.loadNote(QStringLiteral("Qt入门"));
        QVERIFY(note.ok());
        note.value.markdown.remove(QStringLiteral("[[事件循环]]"));
        QVERIFY(lib.store.saveNote(note.value, p3::SaveMode::UpdateExisting).ok());
        QVERIFY(snapshot.refresh(lib.store).ok());
        QCOMPARE(snapshot.graph().edges.size(), 2);

        QStringList backlinks;
        for (const auto& edge : snapshot.graph().edges) {
            if (edge.targetId == QStringLiteral("事件循环")) {
                backlinks.append(edge.sourceId);
            }
        }
        QCOMPARE(backlinks, QStringList{QStringLiteral("信号槽")});
    }

    void readAndIndexFailuresPreserveLastCompleteSnapshot()
    {
        Library lib;
        QVERIFY(lib.copySamples());
        SavedNoteSnapshot snapshot({&lib.search, &lib.graph});
        QVERIFY(snapshot.refresh(lib.store).ok());
        const auto oldBody = snapshot.notes().first().markdown;
        auto changed = snapshot.notes().first();
        changed.markdown = QStringLiteral("已保存的新版本");
        QVERIFY(lib.store.saveNote(changed, p3::SaveMode::UpdateExisting).ok());

        lib.store.failList = true;
        QCOMPARE(snapshot.refresh(lib.store).code, p3::StorageError::ReadFailed);
        QVERIFY(!snapshot.isCurrent());
        lib.store.failList = false;
        lib.store.unreadable = QStringLiteral("事件循环");
        const auto failedRead = snapshot.refresh(lib.store);
        QVERIFY(failedRead.message.contains(lib.store.unreadable));
        QVERIFY(failedRead.message.contains(QStringLiteral("模拟读取故障")));
        QCOMPARE(lib.search.attempts, 1);
        QCOMPARE(lib.graph.calls, 1);
        QCOMPARE(snapshot.notes().first().markdown, oldBody);

        lib.store.unreadable.clear();
        lib.search.fail = true;
        QCOMPARE(snapshot.refresh(lib.store).code, p3::StorageError::WriteFailed);
        QVERIFY(!snapshot.isCurrent());
        QCOMPARE(snapshot.notes().first().markdown, oldBody);
        QCOMPARE(lib.graph.calls, 1);
        lib.search.fail = false;
        QVERIFY(snapshot.refresh(lib.store).ok());
        QVERIFY(snapshot.isCurrent());
        QCOMPARE(snapshot.notes().first().markdown, changed.markdown);
        QCOMPARE(lib.graph.received.first().markdown, changed.markdown);
    }

    void cancelledSwitchAndFailedSaveKeepDraft()
    {
        Library lib;
        QVERIFY(lib.copySamples());
        MainWindow window(lib.store, lib.directory.path(), {&lib.search, &lib.graph});
        window.show();
        auto* list = window.findChild<QListWidget*>("noteList");
        auto* editor = window.findChild<QPlainTextEdit*>("noteEditor");
        list->setCurrentRow(0);
        const auto draft = QStringLiteral("取消后保留的草稿");
        editor->setPlainText(draft);
        clickDialogButton(QStringLiteral("取消"));
        list->setCurrentRow(1);
        QCOMPARE(list->currentRow(), 0);
        QCOMPARE(editor->toPlainText(), draft);
        QCOMPARE(lib.graph.calls, 1);

        lib.store.failWrite = true;
        QTimer::singleShot(0, [] {
            auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            QVERIFY(box);
            QCOMPARE(box->windowTitle(), QStringLiteral("保存笔记失败"));
            box->accept();
        });
        window.findChild<QPushButton*>("saveNoteButton")->click();
        QCOMPARE(lib.search.attempts, 1);
        QCOMPARE(lib.graph.calls, 1);
        QCOMPARE(editor->toPlainText(), draft);
        lib.store.failWrite = false;
        clickDialogButton(QStringLiteral("保存"));
        list->setCurrentRow(1);
        QCOMPARE(list->currentRow(), 1);
        QCOMPARE(lib.search.attempts, 2);
        QCOMPARE(lib.graph.received.first().markdown, draft);
        QCOMPARE(editor->toPlainText(), lib.search.received.at(1).markdown);
    }

    void savedFileSurvivesPartialReadAndUiRetry()
    {
        Library lib;
        QVERIFY(lib.copySamples());
        MainWindow window(lib.store, lib.directory.path(), {&lib.search, &lib.graph});
        window.show();
        auto* retry = window.findChild<QPushButton*>("retrySnapshotButton");
        auto* editor = window.findChild<QPlainTextEdit*>("noteEditor");
        window.openNote(QStringLiteral("Qt入门"));
        const QString revised = QStringLiteral("保存成功，等待刷新");
        editor->setPlainText(revised);
        lib.store.unreadable = QStringLiteral("信号槽");
        window.findChild<QPushButton*>("saveNoteButton")->click();
        QVERIFY(retry->isVisible());
        QVERIFY(window.statusBar()->currentMessage().contains(QStringLiteral("已保存")));
        QVERIFY(retry->toolTip().contains(lib.store.unreadable));
        QCOMPARE(lib.store.loadNote(QStringLiteral("Qt入门")).value.markdown, revised);
        QCOMPARE(lib.search.attempts, 1);
        QCOMPARE(lib.graph.calls, 1);

        editor->setPlainText(QStringLiteral("下一次编辑"));
        lib.store.unreadable.clear();
        retry->click();
        QVERIFY(!retry->isVisible());
        QCOMPARE(lib.search.received.first().markdown, revised);
        QCOMPARE(lib.graph.received.first().markdown, revised);
        QCOMPARE(editor->toPlainText(), QStringLiteral("下一次编辑"));
    }

    void linkedPanelsNavigateAndFollowSavedUpdates()
    {
        Library lib;
        QVERIFY(lib.copySamples());
        const p3::NoteGraphBuilder graphBuilder;
        p3::SqliteSearchIndex searchIndex;
        MainWindow window(lib.store, lib.directory.path(), {&searchIndex, &graphBuilder});
        window.show();
        auto* sidebar = window.findChild<QTabWidget*>("libraryTabs");
        auto* workspace = window.findChild<QTabWidget*>("noteWorkspace");
        auto* search = window.findChild<SearchPanel*>();
        auto* backlinks = window.findChild<BacklinksPanel*>();
        auto* graph = window.findChild<GraphView*>();
        auto* panel = window.findChild<NoteEditorPanel*>();
        auto* input = search->findChild<QLineEdit*>("searchInput");
        auto* results = search->findChild<QListWidget*>("searchResults");
        auto* notes = window.findChild<QListWidget*>("noteList");
        auto* editor = panel->findChild<QPlainTextEdit*>("noteEditor");
        auto* preview = panel->findChild<QTextBrowser*>("markdownPreview");
        auto* sources = backlinks->findChild<QListWidget*>("backlinksList");
        auto* save = window.findChild<QPushButton*>("saveNoteButton");

        const QString intro = QStringLiteral("Qt入门");
        const QString loop = QStringLiteral("事件循环");
        const QString signal = QStringLiteral("信号槽");
        const QString keyword = QStringLiteral("队列");
        const QString loopLink = QStringLiteral("[[事件循环]]");

        QVERIFY(searchIndex.ftsAvailable());
        QCOMPARE(searchIndex.indexedNoteCount(), 3);
        sidebar->setCurrentWidget(search);
        input->setText(keyword);
        QTest::keyClick(input, Qt::Key_Return);
        QCOMPARE(results->count(), 1);
        QCOMPARE(results->item(0)->data(Qt::UserRole).toString(), intro);
        QVERIFY(results->item(0)->data(Qt::UserRole + 2).toString().contains(keyword));
        QCoreApplication::processEvents();
        QTest::mouseClick(results->viewport(), Qt::LeftButton, Qt::NoModifier,
                          results->visualItemRect(results->item(0)).center());
        QCOMPARE(notes->currentItem()->data(Qt::UserRole).toString(), intro);

        const auto initial = editor->toPlainText();
        const auto draft = initial + QStringLiteral("\n未保存的内容");
        editor->setPlainText(draft);
        panel->refreshPreview();
        clickDialogButton(QStringLiteral("取消"));
        clickPreviewLink(preview, loopLink);
        QCOMPARE(editor->toPlainText(), draft);
        QCOMPARE(notes->currentItem()->data(Qt::UserRole).toString(), intro);

        editor->setPlainText(initial);
        panel->refreshPreview();
        QTimer::singleShot(0, [] {
            auto* dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            QCOMPARE(dialog->windowTitle(), QStringLiteral("双链目标缺失"));
            QVERIFY(dialog->text().contains(QStringLiteral("待补笔记")));
            dialog->accept();
        });
        clickPreviewLink(preview, QStringLiteral("[[待补笔记]]"));
        QCOMPARE(notes->currentItem()->data(Qt::UserRole).toString(), intro);
        clickPreviewLink(preview, loopLink);
        QCOMPARE(notes->currentItem()->data(Qt::UserRole).toString(), loop);
        QCOMPARE(backlinks->sourceIds(), (QStringList{intro, signal}));

        sidebar->setCurrentWidget(backlinks);
        QCoreApplication::processEvents();
        QTest::mouseClick(sources->viewport(), Qt::LeftButton, Qt::NoModifier,
                          sources->visualItemRect(sources->item(0)).center());
        QCOMPARE(notes->currentItem()->data(Qt::UserRole).toString(), intro);

        workspace->setCurrentWidget(graph);
        QCoreApplication::processEvents();
        QCOMPARE(graph->displayedNodeCount(), 3);
        QCOMPARE(graph->displayedEdgeCount(), 3);
        QCOMPARE(graph->displayedMissingCount(), 1);
        QTest::mouseClick(graph->viewport(), Qt::LeftButton, Qt::NoModifier,
                          graph->mapFromScene(graph->nodePosition(signal)));
        QCOMPARE(notes->currentItem()->data(Qt::UserRole).toString(), signal);
        QCOMPARE(workspace->currentWidget(), static_cast<QWidget*>(panel));

        window.openNote(intro);
        auto revised = editor->toPlainText();
        revised.remove(loopLink);
        revised.remove(keyword);
        editor->setPlainText(revised);
        QCOMPARE(results->count(), 1);
        QCOMPARE(graph->displayedEdgeCount(), 3);
        save->click();
        QCOMPARE(results->count(), 0);
        QCOMPARE(graph->displayedEdgeCount(), 2);

        window.openNote(loop);
        QCOMPARE(backlinks->sourceIds(), QStringList{signal});
        QVERIFY(window.close());

        p3::FileNoteStore reopenedStore(lib.directory.path());
        p3::SqliteSearchIndex reopenedIndex;
        MainWindow reopened(reopenedStore, lib.directory.path(), {&reopenedIndex, &graphBuilder});
        reopened.show();
        QCOMPARE(reopenedIndex.indexedNoteCount(), 3);
        reopened.findChild<QLineEdit*>("searchInput")->setText(keyword);
        reopened.findChild<QPushButton*>("searchButton")->click();
        QCOMPARE(reopened.findChild<QListWidget*>("searchResults")->count(), 0);
        QCOMPARE(reopened.findChild<GraphView*>()->displayedEdgeCount(), 2);
        reopened.openNote(loop);
        QCOMPARE(reopened.findChild<BacklinksPanel*>()->sourceIds(), QStringList{signal});
        reopened.openNote(intro);
        QCOMPARE(reopened.findChild<QPlainTextEdit*>("noteEditor")->toPlainText(), revised);
    }

    void failedRefreshClearsPanelsUntilRetry()
    {
        Library lib;
        QVERIFY(lib.copySamples());
        const p3::NoteGraphBuilder graphBuilder;
        MainWindow window(lib.store, lib.directory.path(), {&lib.search, &graphBuilder});
        window.show();
        auto* graph = window.findChild<GraphView*>();
        auto* backlinks = window.findChild<BacklinksPanel*>();
        auto* search = window.findChild<SearchPanel*>();
        auto* results = search->findChild<QListWidget*>("searchResults");
        search->findChild<QLineEdit*>("searchInput")->setText(QStringLiteral("队列"));
        search->findChild<QPushButton*>("searchButton")->click();
        window.openNote(QStringLiteral("事件循环"));
        QCOMPARE(results->count(), 1);
        QCOMPARE(backlinks->sourceIds().size(), 2);
        QCOMPARE(graph->displayedEdgeCount(), 3);

        lib.store.unreadable = QStringLiteral("信号槽");
        window.findChild<QPlainTextEdit*>("noteEditor")->setPlainText(QStringLiteral("已修改"));
        window.findChild<QPushButton*>("saveNoteButton")->click();
        QCOMPARE(results->count(), 0);
        QCOMPARE(lib.search.queries.size(), 1);
        QVERIFY(backlinks->sourceIds().isEmpty());
        QCOMPARE(graph->displayedNodeCount(), 0);

        lib.store.unreadable.clear();
        window.findChild<QPushButton*>("retrySnapshotButton")->click();
        QCOMPARE(results->count(), 1);
        QCOMPARE(lib.search.queries.size(), 2);
        QCOMPARE(backlinks->sourceIds().size(), 2);
        QCOMPARE(graph->displayedEdgeCount(), 3);
    }
};

QTEST_MAIN(SnapshotTests)
#include "SnapshotTests.moc"
