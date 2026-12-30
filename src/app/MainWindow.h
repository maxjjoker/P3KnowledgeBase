#pragma once

#include <QMainWindow>
#include <p3/Contracts.h>

class QCloseEvent;
class QListWidget;
class QPushButton;
class NoteEditorPanel;

class MainWindow final : public QMainWindow, public p3::NoteNavigator {
public:
    MainWindow(p3::NoteStore& store, const QString& libraryPath, QWidget* parent = nullptr);
    void openNote(const p3::NoteId& id) override;

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void createNote();
    bool saveCurrentNote();
    bool confirmLeaveNote();
    void displayNote(const p3::Note& note);
    void reloadNoteList();
    void selectOpenNote();
    void reportError(const QString& title, const p3::StorageStatus& status);

    p3::NoteStore& m_store;
    NoteEditorPanel* m_editor = nullptr;
    QListWidget* m_noteList = nullptr;
    QPushButton* m_saveButton = nullptr;
    p3::NoteId m_openNoteId;
    QString m_savedEditorText;
};
