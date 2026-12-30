#include "MainWindow.h"
#include "noteditorpanel.h"

#include <QCloseEvent>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStatusBar>
#include <QVBoxLayout>

MainWindow::MainWindow(p3::NoteStore& store, const QString& libraryPath, QWidget* parent)
    : QMainWindow(parent), m_store(store)
{
    setWindowTitle(QStringLiteral("P3 知识库"));
    resize(1040, 640);
    setMinimumSize(840, 460);

    auto* splitView = new QSplitter(Qt::Horizontal, this);

    auto* sidebar = new QWidget(splitView);
    auto* sidebarLayout = new QVBoxLayout(sidebar);
    auto* libraryLabel = new QLabel(QStringLiteral("笔记列表"), sidebar);
    libraryLabel->setToolTip(libraryPath);
    sidebarLayout->addWidget(libraryLabel);

    auto* actions = new QHBoxLayout;
    auto* newNoteButton = new QPushButton(QStringLiteral("新建"), sidebar);
    newNoteButton->setObjectName(QStringLiteral("newNoteButton"));
    m_saveButton = new QPushButton(QStringLiteral("保存"), sidebar);
    m_saveButton->setObjectName(QStringLiteral("saveNoteButton"));
    m_saveButton->setEnabled(false);
    actions->addWidget(newNoteButton);
    actions->addWidget(m_saveButton);
    sidebarLayout->addLayout(actions);

    m_noteList = new QListWidget(sidebar);
    m_noteList->setObjectName(QStringLiteral("noteList"));
    sidebarLayout->addWidget(m_noteList);

    auto* editorPanel = new NoteEditorPanel(splitView);
    m_editor = editorPanel;
    editorPanel->setEnabled(false);

    connect(newNoteButton, &QPushButton::clicked, this, &MainWindow::createNote);
    connect(m_saveButton, &QPushButton::clicked, this, [this] { saveCurrentNote(); });
    connect(m_noteList, &QListWidget::currentItemChanged, this,
            [this](const QListWidgetItem* current) {
                if (current) {
                    openNote(current->data(Qt::UserRole).toString());
                }
            });

    connect(editorPanel, &NoteEditorPanel::previewRefreshed, this,
            [this](const QString& markdown) {
                statusBar()->showMessage(
                    QStringLiteral("预览已刷新（%1 个字符）").arg(markdown.size()));
            });

    splitView->addWidget(sidebar);
    splitView->addWidget(editorPanel);
    splitView->setChildrenCollapsible(false);
    splitView->setSizes({220, 820});
    splitView->setStretchFactor(1, 1);
    setCentralWidget(splitView);

    statusBar()->showMessage(QStringLiteral("知识库目录：%1").arg(libraryPath));
    reloadNoteList();
}

void MainWindow::openNote(const p3::NoteId& id)
{
    if (id == m_openNoteId) {
        return;
    }

    const auto loaded = m_store.loadNote(id);
    if (!loaded.ok()) {
        selectOpenNote();
        reportError(QStringLiteral("打开笔记失败"), loaded.status);
        return;
    }

    if (!confirmLeaveNote()) {
        selectOpenNote();
        return;
    }

    displayNote(loaded.value);
    selectOpenNote();
    statusBar()->showMessage(QStringLiteral("已打开《%1》").arg(m_openNoteId));
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (confirmLeaveNote()) {
        QMainWindow::closeEvent(event);
    } else {
        event->ignore();
    }
}

void MainWindow::createNote()
{
    bool accepted = false;
    const QString title = QInputDialog::getText(this, QStringLiteral("新建笔记"),
                                               QStringLiteral("笔记标题"), QLineEdit::Normal,
                                               {}, &accepted).trimmed();
    if (!accepted || !confirmLeaveNote()) {
        return;
    }

    const p3::Note note{title, title, {}};
    const auto status = m_store.saveNote(note, p3::SaveMode::CreateNew);
    if (!status.ok()) {
        reportError(QStringLiteral("新建笔记失败"), status);
        return;
    }

    displayNote(note);
    statusBar()->showMessage(QStringLiteral("已新建《%1》").arg(m_openNoteId));
    reloadNoteList();
}

bool MainWindow::saveCurrentNote()
{
    if (m_openNoteId.isEmpty()) {
        return true;
    }

    const QString text = m_editor->markdown();
    if (text == m_savedEditorText) {
        statusBar()->showMessage(QStringLiteral("《%1》已保存").arg(m_openNoteId));
        return true;
    }

    const p3::Note note{m_openNoteId, m_openNoteId, text};
    const auto status = m_store.saveNote(note, p3::SaveMode::UpdateExisting);
    if (!status.ok()) {
        reportError(QStringLiteral("保存笔记失败"), status);
        return false;
    }

    m_savedEditorText = text;
    statusBar()->showMessage(QStringLiteral("已保存《%1》").arg(m_openNoteId));
    return true;
}

bool MainWindow::confirmLeaveNote()
{
    if (m_openNoteId.isEmpty() || m_editor->markdown() == m_savedEditorText) {
        return true;
    }

    QMessageBox dialog(QMessageBox::Warning, QStringLiteral("有未保存的修改"),
                       QStringLiteral("保存《%1》的修改吗？").arg(m_openNoteId),
                       QMessageBox::NoButton, this);
    auto* save = dialog.addButton(QStringLiteral("保存"), QMessageBox::AcceptRole);
    auto* discard = dialog.addButton(QStringLiteral("放弃修改"), QMessageBox::DestructiveRole);
    auto* cancel = dialog.addButton(QStringLiteral("取消"), QMessageBox::RejectRole);
    dialog.setDefaultButton(save);
    dialog.setEscapeButton(cancel);
    dialog.exec();
    if (dialog.clickedButton() == save) {
        return saveCurrentNote();
    }
    return dialog.clickedButton() == discard;
}

void MainWindow::displayNote(const p3::Note& note)
{
    m_openNoteId = note.id;
    m_editor->setMarkdown(note.markdown);
    // 编辑器会归一化显示用的换行，使用它接收后的正文判断是否被编辑。
    m_savedEditorText = m_editor->markdown();
    m_editor->setEnabled(true);
    m_saveButton->setEnabled(true);
}

void MainWindow::reloadNoteList()
{
    const auto result = m_store.listNotes();
    if (!result.ok()) {
        reportError(QStringLiteral("读取笔记列表失败"), result.status);
        return;
    }

    const QSignalBlocker blocker(m_noteList);
    m_noteList->clear();
    for (const auto& summary : result.value) {
        auto* item = new QListWidgetItem(summary.title, m_noteList);
        item->setData(Qt::UserRole, summary.id);
    }
    selectOpenNote();
}

void MainWindow::selectOpenNote()
{
    const QSignalBlocker blocker(m_noteList);
    for (int row = 0; row < m_noteList->count(); ++row) {
        if (m_noteList->item(row)->data(Qt::UserRole).toString() == m_openNoteId) {
            m_noteList->setCurrentRow(row);
            return;
        }
    }
    m_noteList->setCurrentRow(-1);
}

void MainWindow::reportError(const QString& title, const p3::StorageStatus& status)
{
    statusBar()->showMessage(status.message);
    QMessageBox box(QMessageBox::Warning, title, status.message, QMessageBox::Ok, this);
    box.setTextFormat(Qt::PlainText);
    box.exec();
}
