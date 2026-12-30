#pragma once

#include "SavedNoteSnapshot.h"

#include <QMainWindow>
#include <p3/Sprint3.h>
#include <functional>

class QCloseEvent;
class QListWidget;
class QLabel;
class QPushButton;
class QTabWidget;
class BacklinksPanel;
class GraphView;
class NoteEditorPanel;
class SearchPanel;

// Services outlive the window. Empty callbacks use the native desktop dialogs.
struct WindowServices {
    const p3::GraphLayout* layout = nullptr;
    p3::AttachmentStore* attachments = nullptr;
    std::function<QString()> selectFile;
    std::function<bool(const QUrl&)> openFile;
};

class MainWindow final : public QMainWindow, public p3::NoteNavigator {
public:
    MainWindow(p3::NoteStore& store, const QString& libraryPath, QWidget* parent = nullptr);
    MainWindow(p3::NoteStore& store, const QString& libraryPath,
               SnapshotConsumers consumers, QWidget* parent = nullptr);
    MainWindow(p3::NoteStore& store, const QString& libraryPath, SnapshotConsumers consumers,
               WindowServices services, QWidget* parent = nullptr);
    void openNote(const p3::NoteId& id) override;

protected:
    void closeEvent(QCloseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QWidget* backendPanel();
    void createNote();
    void setupNoteManagement();
    void manageNote(const p3::NoteId& id, bool rename);
    void showTrash();
    void showStartPage();
    void refreshAfterChange(const p3::NoteId& preferredId, const QString& message);
    QWidget* createStartPage();
    void updateSaveState();
    void importAttachment();
    void openAttachment(const QString& relativePath);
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
    WindowServices m_services;
    QPushButton* m_retryRefresh = nullptr;
    QLabel* m_noteTotal = nullptr;
    QTabWidget* m_workspace = nullptr;
    NoteEditorPanel* m_editor = nullptr;
    SearchPanel* m_searchPanel = nullptr;
    BacklinksPanel* m_backlinks = nullptr;
    GraphView* m_graphView = nullptr;
    QListWidget* m_noteList = nullptr;
    QPushButton* m_saveButton = nullptr;
    p3::NoteId m_openNoteId;
    QString m_savedEditorText;
    QString m_diskText;
    QString m_searchQuery;
};
