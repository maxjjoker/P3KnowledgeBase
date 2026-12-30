#include "MainWindow.h"
#include "SqlDiagnostics.h"
#include "SqlCheck.h"
#include "WorkspaceStyle.h"
#include <QPlainTextEdit>
#include <QShortcut>
#include "BacklinksPanel.h"
#include "GraphView.h"
#include "SearchPanel.h"
#include "noteditorpanel.h"

#include <QCloseEvent>
#include <QDesktopServices>
#include <QFileDialog>
#include <QUrl>
#include <utility>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStyle>
#include <QTextDocument>
#include <QStatusBar>
#include <QTabWidget>
#include <QVBoxLayout>

namespace {
// Only the number of unresolved links is rendered. Keep the zoom and pan
// when a save changes prose, but not the nodes, arrows or counters.
bool sameDrawing(const p3::LinkGraph& a, const p3::LinkGraph& b)
{
    if (a.nodes.size() != b.nodes.size() || a.edges.size() != b.edges.size()
        || a.missing.size() != b.missing.size()) return false;
    for (qsizetype i = 0; i < a.nodes.size(); ++i) {
        if (a.nodes[i].id != b.nodes[i].id || a.nodes[i].title != b.nodes[i].title)
            return false;
    }
    for (qsizetype i = 0; i < a.edges.size(); ++i) {
        if (a.edges[i].sourceId != b.edges[i].sourceId || a.edges[i].targetId != b.edges[i].targetId)
            return false;
    }
    return true;
}
}

MainWindow::MainWindow(p3::NoteStore& store, const QString& libraryPath, QWidget* parent)
    : MainWindow(store, libraryPath, SnapshotConsumers{}, parent)
{
}

MainWindow::MainWindow(p3::NoteStore& store, const QString& libraryPath,
                       SnapshotConsumers consumers, QWidget* parent)
    : MainWindow(store, libraryPath, consumers, WindowServices{}, parent)
{
}

MainWindow::MainWindow(p3::NoteStore& store, const QString& libraryPath, SnapshotConsumers consumers,
                       WindowServices services, QWidget* parent)
    : QMainWindow(parent), m_store(store), m_snapshot(consumers), m_services(std::move(services))
{
    setWindowTitle(QStringLiteral("P3 知识库"));
    setWindowIcon(workspace::notebookIcon());
    setStyleSheet(workspace::styleSheet());
    resize(1180, 700);
    setMinimumSize(1000, 460);

    auto* splitView = new QSplitter(Qt::Horizontal, this);

    splitView->setObjectName("librarySplit");
    splitView->setHandleWidth(12);
    auto* sidebar = new QWidget(splitView);
    sidebar->setObjectName("librarySidebar");
    sidebar->setAttribute(Qt::WA_StyledBackground);
    auto* sidebarLayout = new QVBoxLayout(sidebar);
    sidebarLayout->setContentsMargins(16, 20, 16, 12);
    sidebarLayout->setSpacing(14);
    auto* libraryHeading = new QHBoxLayout();
    auto* mark = new QLabel(sidebar);
    mark->setPixmap(windowIcon().pixmap(30, 30));
    libraryHeading->addWidget(mark);
    auto* libraryLabel = new QLabel(QStringLiteral("本地知识库"), sidebar);
    libraryLabel->setObjectName("libraryName");
    libraryLabel->setToolTip(libraryPath);
    libraryHeading->addWidget(libraryLabel, 1);
    m_noteTotal = new QLabel(sidebar);
    m_noteTotal->setObjectName("noteTotal");
    libraryHeading->addWidget(m_noteTotal);
    sidebarLayout->addLayout(libraryHeading);

    auto* actions = new QHBoxLayout;
    auto* newNoteButton = new QPushButton(QStringLiteral("新建"), sidebar);
    newNoteButton->setObjectName(QStringLiteral("newNoteButton"));
    m_saveButton = new QPushButton(QStringLiteral("保存"), sidebar);
    m_saveButton->setObjectName(QStringLiteral("saveNoteButton"));
    m_saveButton->setEnabled(false);
    newNoteButton->setShortcut(QKeySequence::New);
    newNoteButton->setToolTip("新建笔记  Ctrl+N");
    auto* saveShortcut = new QShortcut(QKeySequence::Save, this);
    connect(saveShortcut, &QShortcut::activated, this, [this] { saveCurrentNote(); });
    m_saveButton->setToolTip("保存当前笔记  Ctrl+S");
    actions->addWidget(newNoteButton);
    actions->addWidget(m_saveButton);
    sidebarLayout->addLayout(actions);

    auto* sidebarTabs = new QTabWidget(sidebar);
    sidebarTabs->setObjectName(QStringLiteral("libraryTabs"));
    m_noteList = new QListWidget(sidebarTabs);
    m_noteList->setObjectName(QStringLiteral("noteList"));
    m_noteList->setUniformItemSizes(true);
    m_noteList->setIconSize(QSize(16, 16));
    m_noteList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_searchPanel = new SearchPanel(sidebarTabs);
    m_backlinks = new BacklinksPanel(sidebarTabs);
    sidebarTabs->addTab(m_noteList, QStringLiteral("笔记"));
    sidebarTabs->addTab(m_searchPanel, QStringLiteral("搜索"));
    sidebarTabs->addTab(m_backlinks, QStringLiteral("反链"));
    sidebarLayout->addWidget(sidebarTabs, 1);
    auto* bin = new QPushButton(QStringLiteral("回收站"), sidebar);
    bin->setObjectName("trashButton");
    bin->setIcon(style()->standardIcon(QStyle::SP_TrashIcon));
    bin->setToolTip(QStringLiteral("查看并恢复本知识库中删除的笔记"));
    auto* tools = new QHBoxLayout;
    tools->addWidget(bin);
    auto* sql = dynamic_cast<p3::SqlProbe*>(&store);
    if (!sql) sql = dynamic_cast<p3::SqlProbe*>(consumers.search);
    if (sql) {
        auto* check = new QPushButton(QStringLiteral("SQLite 自检"), sidebar);
        check->setObjectName("sqlCheckButton");
        check->setToolTip(QStringLiteral("检查 QSQLITE 驱动、数据库文件和笔记索引"));
        check->setStyleSheet("QPushButton {background:#eef4ff;color:#164bbb;border:1px solid #c7daf7;"
                             "font-size:14px;padding:8px 10px;border-radius:8px;}"
                             "QPushButton:hover {background:#deebff;}");
        tools->addWidget(check);
        connect(check, &QPushButton::clicked, this, [this, sql] {
            showSqlDiagnostics(this, *sql, m_snapshot.isCurrent());
        });
    }
    sidebarLayout->addLayout(tools);
    if (auto* panel = backendPanel()) sidebarLayout->addWidget(panel);
    connect(bin, &QPushButton::clicked, this, &MainWindow::showTrash);
    setupNoteManagement();

    auto* right = new QWidget(splitView);
    auto* rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 9, 14, 12);
    m_workspace = new QTabWidget(right);
    rightLayout->addWidget(m_workspace);
    m_workspace->setObjectName(QStringLiteral("noteWorkspace"));
    auto* editorPanel = new NoteEditorPanel(m_workspace);
    m_editor = editorPanel;
    editorPanel->setEnabled(false);
    m_graphView = new GraphView(m_workspace);
    m_editor->hide();
    m_workspace->addTab(createStartPage(), QStringLiteral("开始"));
    m_workspace->addTab(m_graphView, QStringLiteral("图谱"));

    auto* quickSearch = new QShortcut(QKeySequence("Ctrl+K"), this);
    connect(quickSearch, &QShortcut::activated, this, [this, sidebarTabs] {
        sidebarTabs->setCurrentWidget(m_searchPanel);
        auto* input = m_searchPanel->findChild<QLineEdit*>("searchInput");
        input->setFocus();
        input->selectAll();
    });
    auto* preview = new QShortcut(QKeySequence("Ctrl+Return"), this);
    connect(preview, &QShortcut::activated, this, [this] {
        if (m_workspace->currentWidget() == m_editor) m_editor->refreshPreview();
    });
    auto* body = m_editor->findChild<QPlainTextEdit*>("noteEditor");
    connect(body, &QPlainTextEdit::textChanged, this, &MainWindow::updateSaveState);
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
    connect(editorPanel, &NoteEditorPanel::importAttachmentRequested, this, &MainWindow::importAttachment);
    connect(editorPanel, &NoteEditorPanel::attachmentActivated, this, &MainWindow::openAttachment);
    connect(editorPanel, &NoteEditorPanel::linkActivated, this, &MainWindow::openWikiLink);
    connect(editorPanel, &NoteEditorPanel::previewRefreshed, this,
            [this](const QString& markdown) {
                statusBar()->showMessage(
                    QStringLiteral("预览已刷新（%1 个字符）").arg(markdown.size()));
            });

    splitView->addWidget(sidebar);
    splitView->addWidget(right);
    splitView->setChildrenCollapsible(false);
    splitView->setSizes({330, 830});
    splitView->setStretchFactor(1, 1);
    setCentralWidget(splitView);

    m_retryRefresh = new QPushButton(QStringLiteral("笔记数据未更新，点击重试"), this);
    m_retryRefresh->setObjectName(QStringLiteral("retrySnapshotButton"));
    statusBar()->addPermanentWidget(m_retryRefresh);
    auto* hint = new QLabel(QStringLiteral("右键笔记管理     Ctrl+K 搜索     Ctrl+S 保存     Ctrl+Enter 预览"), this);
    hint->setObjectName("shortcuts");
    statusBar()->addPermanentWidget(hint);
    connect(m_retryRefresh, &QPushButton::clicked, this, [this] {
        refreshSavedNotes(QStringLiteral("笔记数据已更新"), true);
    });
    refreshSavedNotes(QStringLiteral("知识库已就绪"), true);
    statusBar()->setToolTip(libraryPath);
}

QWidget* MainWindow::createStartPage()
{
    auto* start = new QWidget(m_workspace);
    start->setObjectName("startPage");
    start->setAttribute(Qt::WA_StyledBackground);
    auto* column = new QVBoxLayout(start);
    column->setSpacing(16);
    column->addStretch();
    auto* mark = new QLabel(start);
    mark->setPixmap(windowIcon().pixmap(64, 64));
    column->addWidget(mark, 0, Qt::AlignHCenter);
    auto* title = new QLabel(QStringLiteral("打开或新建一篇笔记"), start);
    title->setObjectName("startTitle");
    column->addWidget(title, 0, Qt::AlignHCenter);
    auto* caption = new QLabel(QStringLiteral("从左侧选择笔记，或按 Ctrl+K 搜索标题和正文。"), start);
    caption->setObjectName("startCaption");
    column->addWidget(caption, 0, Qt::AlignHCenter);
    auto* create = new QPushButton(QStringLiteral("新建笔记    Ctrl+N"), start);
    create->setObjectName("startCreate");
    connect(create, &QPushButton::clicked, this, &MainWindow::createNote);
    column->addSpacing(6);
    column->addWidget(create, 0, Qt::AlignHCenter);
    column->addStretch();
    return start;
}

void MainWindow::updateSaveState()
{
    if (m_openNoteId.isEmpty()) return;
    const bool dirty = m_editor->markdown() != m_savedEditorText;
    auto* state = m_editor->findChild<QLabel*>("panelSubtitle");
    state->setText(dirty ? QStringLiteral("未保存   ·   Ctrl+S 保存") : QStringLiteral("已保存到本地"));
    m_workspace->setTabText(0, dirty ? QStringLiteral("编辑  •") : QStringLiteral("编辑"));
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

void MainWindow::importAttachment()
{
    if (m_openNoteId.isEmpty() || !m_services.attachments) return;
    const QString source = m_services.selectFile
        ? m_services.selectFile()
        : QFileDialog::getOpenFileName(this, QStringLiteral("选择要复制到知识库的附件"), {},
                                       QStringLiteral("图片和 PDF (*.png *.jpg *.jpeg *.pdf)"));
    if (source.isEmpty()) return;

    const auto result = m_services.attachments->importFile(source);
    if (!result.ok()) {
        reportError(QStringLiteral("导入附件失败"), result.status);
        return;
    }
    m_editor->insertAttachment(result.value);
    statusBar()->showMessage(QStringLiteral("附件已复制到知识库，请保存笔记以保留链接。"));
}

void MainWindow::openAttachment(const QString& relativePath)
{
    if (m_openNoteId.isEmpty() || !m_services.attachments) return;
    const auto result = m_services.attachments->resolve(relativePath);
    if (!result.ok()) {
        reportError(QStringLiteral("打开附件失败"), result.status);
        return;
    }
    const auto url = QUrl::fromLocalFile(result.value);
    const bool opened = m_services.openFile ? m_services.openFile(url) : QDesktopServices::openUrl(url);
    if (!opened) {
        reportError(QStringLiteral("打开附件失败"),
                    {p3::StorageError::ReadFailed, QStringLiteral("请检查系统是否已安装对应的图片或 PDF 阅读器。")});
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
    const auto status = m_store.updateNote(note, m_diskText);
    if (!status.ok()) {
        reportError(QStringLiteral("保存笔记失败"), status);
        return false;
    }

    m_diskText = text;
    m_savedEditorText = text;
    updateSaveState();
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
    dialog.setTextFormat(Qt::PlainText);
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
    if (m_openNoteId.isEmpty()) {
        auto* start = m_workspace->widget(0);
        m_workspace->removeTab(0);
        start->deleteLater();
        m_workspace->insertTab(0, m_editor, QStringLiteral("编辑"));
    }
    m_openNoteId = note.id;
    auto* title = m_editor->findChild<QLabel*>("panelTitle");
    title->setText(title->fontMetrics().elidedText(note.title, Qt::ElideRight, 240));
    title->setToolTip(note.title);
    m_diskText = note.markdown;
    m_editor->setMarkdown(note.markdown);
    // 编辑器会归一化显示用的换行，使用它接收后的正文判断是否被编辑。
    m_savedEditorText = m_editor->markdown();
    m_editor->setEnabled(true);
    updateSaveState();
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
    const bool hadGraph = m_snapshot.isCurrent();
    const auto previous = m_snapshot.graph();
    const auto status = m_snapshot.refresh(m_store);
    if (!status.ok()) {
        m_graphView->setGraph({});
    } else if (!hadGraph || !sameDrawing(previous, m_snapshot.graph())) {
        const auto& graph = m_snapshot.graph();
        if (m_services.layout) m_graphView->setLayoutGraph(graph, m_services.layout->layout(graph));
        else m_graphView->setGraph(graph);
    }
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
    m_noteTotal->setText(QStringLiteral("%1 篇").arg(m_snapshot.catalog().size()));
    const auto page = workspace::pageIcon();
    for (const auto& summary : m_snapshot.catalog()) {
        auto* item = new QListWidgetItem(page, summary.title, m_noteList);
        item->setToolTip(Qt::convertFromPlainText(summary.title + QStringLiteral("\n右键可重命名或删除")));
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
