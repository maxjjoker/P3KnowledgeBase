#include "MainWindow.h"
#include "BacklinksPanel.h"
#include "GraphView.h"
#include "SearchPanel.h"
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
#include <QTabWidget>
#include <QVBoxLayout>

MainWindow::MainWindow(p3::NoteStore& store, const QString& libraryPath, QWidget* parent)
    : MainWindow(store, libraryPath, SnapshotConsumers{}, parent)
{
}

MainWindow::MainWindow(p3::NoteStore& store, const QString& libraryPath,
                       SnapshotConsumers consumers, QWidget* parent)
    : QMainWindow(parent), m_store(store), m_snapshot(consumers)
{
    setWindowTitle(QStringLiteral("P3 知识库"));
    resize(1160, 680);
    setMinimumSize(1000, 460);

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

    auto* sidebarTabs = new QTabWidget(sidebar);
    sidebarTabs->setObjectName(QStringLiteral("libraryTabs"));
    m_noteList = new QListWidget(sidebarTabs);
    m_noteList->setObjectName(QStringLiteral("noteList"));
    m_searchPanel = new SearchPanel(sidebarTabs);
    m_backlinks = new BacklinksPanel(sidebarTabs);
    sidebarTabs->addTab(m_noteList, QStringLiteral("笔记"));
    sidebarTabs->addTab(m_searchPanel, QStringLiteral("搜索"));
    sidebarTabs->addTab(m_backlinks, QStringLiteral("反链"));
    sidebarLayout->addWidget(sidebarTabs, 1);

    m_workspace = new QTabWidget(splitView);
    m_workspace->setObjectName(QStringLiteral("noteWorkspace"));
    auto* editorPanel = new NoteEditorPanel(m_workspace);
    m_editor = editorPanel;
    editorPanel->setEnabled(false);
    m_graphView = new GraphView(m_workspace);
    m_workspace->addTab(editorPanel, QStringLiteral("编辑"));
    m_workspace->addTab(m_graphView, QStringLiteral("图谱"));

    connect(newNoteButton, &QPushButton::clicked, this, &MainWindow::createNote);
    connect(m_saveButton, &QPushButton::clicked, this, [this] { saveCurrentNote(); });
    connect(m_noteList, &QListWidget::currentItemChanged, this,
            [this](const QListWidgetItem* current) {
                if (current) {
                    openNote(current->data(Qt::UserRole).toString());
                }
            });

    connect(m_searchPanel, &SearchPanel::searchRequested, this, [this](const QString& query) {
        m_searchQuery = query.trimmed();
        updateSearchResults();
    });
    connect(m_searchPanel, &SearchPanel::openRequested, this, &MainWindow::openNote);
    connect(m_backlinks, &BacklinksPanel::openRequested, this, &MainWindow::openNote);
    connect(m_graphView, &GraphView::openRequested, this, &MainWindow::openNote);
    connect(editorPanel, &NoteEditorPanel::linkActivated, this, &MainWindow::openWikiLink);
    connect(editorPanel, &NoteEditorPanel::previewRefreshed, this,
            [this](const QString& markdown) {
                statusBar()->showMessage(
                    QStringLiteral("预览已刷新（%1 个字符）").arg(markdown.size()));
            });

    splitView->addWidget(sidebar);
    splitView->addWidget(m_workspace);
    splitView->setChildrenCollapsible(false);
    splitView->setSizes({330, 830});
    splitView->setStretchFactor(1, 1);
    setCentralWidget(splitView);

    m_retryRefresh = new QPushButton(QStringLiteral("笔记数据未更新，点击重试"), this);
    m_retryRefresh->setObjectName(QStringLiteral("retrySnapshotButton"));
    statusBar()->addPermanentWidget(m_retryRefresh);
    connect(m_retryRefresh, &QPushButton::clicked, this, [this] {
        refreshSavedNotes(QStringLiteral("笔记数据已更新"), true);
    });
    refreshSavedNotes(QStringLiteral("知识库目录：%1").arg(libraryPath), true);
}

void MainWindow::openNote(const p3::NoteId& id)
{
    if (id == m_openNoteId) {
        m_workspace->setCurrentWidget(m_editor);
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
    if (m_snapshot.isCurrent()) {
        statusBar()->showMessage(QStringLiteral("已打开《%1》").arg(m_openNoteId));
    }
}

void MainWindow::openWikiLink(const QString& title)
{
    if (!m_snapshot.isCurrent()) {
        statusBar()->showMessage(QStringLiteral("笔记数据未更新，请重试后再打开双链。"));
        return;
    }

    const auto target = title.trimmed().toCaseFolded();
    for (const auto& note : m_snapshot.notes()) {
        if (note.id.trimmed().toCaseFolded() == target) {
            // Navigation may save the current note and replace the snapshot.
            const p3::NoteId id = note.id;
            openNote(id);
            return;
        }
    }
    reportError(QStringLiteral("双链目标缺失"),
                {p3::StorageError::NotFound, QStringLiteral("找不到笔记《%1》。").arg(title)});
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
    refreshSavedNotes(QStringLiteral("已新建《%1》").arg(m_openNoteId), true);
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
    // A body edit can be saved inside currentItemChanged. Keep the active list items alive.
    refreshSavedNotes(QStringLiteral("已保存《%1》").arg(m_openNoteId), false);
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
    m_workspace->setCurrentWidget(m_editor);
    updateBacklinks();
}

void MainWindow::updateSearchResults()
{
    if (m_searchQuery.isEmpty()) {
        return;
    }
    const auto result = m_snapshot.search(m_searchQuery);
    if (result.ok()) {
        m_searchPanel->setResults(result.value);
    } else {
        m_searchPanel->showError(result.status.message);
    }
}

void MainWindow::updateBacklinks()
{
    m_backlinks->setBacklinks(m_openNoteId,
                             m_snapshot.isCurrent() ? m_snapshot.graph() : p3::LinkGraph{});
}

void MainWindow::refreshSavedNotes(const QString& successMessage, bool reloadList)
{
    const auto status = m_snapshot.refresh(m_store);
    m_graphView->setGraph(status.ok() ? m_snapshot.graph() : p3::LinkGraph{});
    updateBacklinks();
    updateSearchResults();
    if (reloadList) {
        reloadNoteList();
    }
    m_retryRefresh->setVisible(!m_snapshot.isCurrent());
    m_retryRefresh->setToolTip(status.message);
    if (status.ok()) {
        statusBar()->showMessage(successMessage);
    } else {
        statusBar()->showMessage(QStringLiteral("%1。刷新失败，%2").arg(successMessage, status.message));
    }
}

void MainWindow::reloadNoteList()
{
    const QSignalBlocker blocker(m_noteList);
    m_noteList->clear();
    for (const auto& summary : m_snapshot.catalog()) {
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
