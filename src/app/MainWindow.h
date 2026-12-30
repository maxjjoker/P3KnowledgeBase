#pragma once

#include "SavedNoteSnapshot.h"

#include <QMainWindow>
#include <p3/Contracts.h>

class QCloseEvent;
class QListWidget;
class QPushButton;
class QTabWidget;
class BacklinksPanel;
class GraphView;
class NoteEditorPanel;
class SearchPanel;

class MainWindow final : public QMainWindow, public p3::NoteNavigator {
public:
    MainWindow(p3::NoteStore& store, const QString& libraryPath, QWidget* parent = nullptr);
    MainWindow(p3::NoteStore& store, const QString& libraryPath,
               SnapshotConsumers consumers, QWidget* parent = nullptr);
    void openNote(const p3::NoteId& id) override;

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void createNote();
    bool saveCurrentNote();
    bool confirmLeaveNote();
    void displayNote(const p3::Note& note);
    void openWikiLink(const QString& title);
    void updateSearchResults();
    void updateBacklinks();
    void refreshSavedNotes(const QString& successMessage, bool reloadList);
    void reloadNoteList();
    void selectOpenNote();
    void reportError(const QString& title, const p3::StorageStatus& status);

    p3::NoteStore& m_store;
    SavedNoteSnapshot m_snapshot;
    QPushButton* m_retryRefresh = nullptr;
    QTabWidget* m_workspace = nullptr;
    NoteEditorPanel* m_editor = nullptr;
    SearchPanel* m_searchPanel = nullptr;
    BacklinksPanel* m_backlinks = nullptr;
    GraphView* m_graphView = nullptr;
    QListWidget* m_noteList = nullptr;
    QPushButton* m_saveButton = nullptr;
    p3::NoteId m_openNoteId;
    QString m_savedEditorText;
    QString m_searchQuery;
};
