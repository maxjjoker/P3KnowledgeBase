#include "MainWindow.h"
#include "MarkdownLinkExtractor.h"
#include "NoteGraphBuilder.h"
#include "WorkspaceStyle.h"
#include "noteditorpanel.h"

#include <QAction>
#include <QFontMetrics>
#include <QDialog>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QShortcut>
#include <QStatusBar>
#include <QTabWidget>
#include <QVBoxLayout>

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    // A right click may concern a different note. Don't change the open draft
    // (or trigger a save dialog) just by showing the context menu.
    if (watched == m_noteList->viewport() && event->type() == QEvent::MouseButtonPress
        && static_cast<QMouseEvent*>(event)->button() == Qt::RightButton) return true;
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::setupNoteManagement()
{
    m_noteList->viewport()->installEventFilter(this);
    m_noteList->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_noteList, &QListWidget::customContextMenuRequested, this, [this](QPoint pos) {
        auto* item = m_noteList->itemAt(pos);
        if (!item) return;
        const QString id = item->data(Qt::UserRole).toString();
        QMenu menu(this);
        menu.setObjectName("noteMenu");
        auto* rename = menu.addAction(QStringLiteral("重命名…\tF2"));
        rename->setObjectName("renameNoteAction");
        auto* remove = menu.addAction(QStringLiteral("删除…\tDel"));
        remove->setObjectName("deleteNoteAction");
        auto* choice = menu.exec(m_noteList->viewport()->mapToGlobal(pos));
        if (choice) manageNote(id, choice == rename);
    });
    const auto shortcut = [this](Qt::Key key, bool rename) {
        auto* action = new QShortcut(QKeySequence(key), m_noteList);
        action->setContext(Qt::WidgetShortcut);
        connect(action, &QShortcut::activated, this, [this, rename] {
            if (const auto* item = m_noteList->currentItem())
                manageNote(item->data(Qt::UserRole).toString(), rename);
        });
    };
    shortcut(Qt::Key_F2, true);
    shortcut(Qt::Key_Delete, false);
}

void MainWindow::manageNote(const p3::NoteId& id, bool rename)
{
    if (!confirmLeaveNote()) return;
    // Recount from a complete disk snapshot. Never claim zero references on read failure.
    const p3::NoteGraphBuilder builder;
    SavedNoteSnapshot latest({nullptr, &builder});
    const auto read = latest.refresh(m_store);
    if (!read.ok()) {
        reportError(QStringLiteral("无法核对引用"), read);
        return;
    }
    p3::Note target;
    for (const auto& note : latest.notes()) {
        if (note.id == id) target = note;
    }
    if (target.id.isEmpty() || (id == m_openNoteId && target.markdown != m_diskText)) {
        reportError(QStringLiteral("笔记已变更"), {p3::StorageError::NameConflict,
                    QStringLiteral("磁盘内容已变化，请重新打开笔记并核对后再试。")});
        return;
    }
    // One graph edge per source/target pair, excluding self-references here.
    QStringList sources;
    for (const auto& edge : latest.graph().edges) {
        if (edge.targetId == id && edge.sourceId != id) sources.append(edge.sourceId);
    }
    const QString references = QStringLiteral("有 %1 篇其他笔记引用了它。").arg(sources.size());
    if (rename) {
        QInputDialog prompt(this);
        prompt.setObjectName("renameNoteDialog");
        prompt.setWindowTitle(QStringLiteral("重命名笔记"));
        prompt.setLabelText(QStringLiteral("输入新标题，库内笔记的相关双链将同步更新。\n") + references);
        prompt.setTextValue(id);
        prompt.setOkButtonText(QStringLiteral("重命名"));
        prompt.setCancelButtonText(QStringLiteral("取消"));
        prompt.resize(410, prompt.sizeHint().height());
        if (prompt.exec() != QDialog::Accepted) return;
        const auto name = prompt.textValue().trimmed();
        if (id == name) return;
        if (!p3::MarkdownLinkExtractor::canLinkTo(name)) {
            reportError(QStringLiteral("重命名失败"), {p3::StorageError::InvalidNoteId,
                        QStringLiteral("标题不能为空，也不能包含方括号或换行。")});
            return;
        }
        const auto status = m_store.renameNote(target, name, [id, name](const QString& markdown) {
            return p3::MarkdownLinkExtractor::rewriteLinks(markdown, id, name);
        });
        if (!status.ok()) {
            reportError(QStringLiteral("重命名失败"), status);
            return;
        }
        const QString focus = m_openNoteId == id || m_openNoteId.isEmpty() ? name : m_openNoteId;
        refreshAfterChange(focus, QStringLiteral("已将《%1》重命名为《%2》，相关双链已更新。").arg(id, name));
        return;
    }

    QMessageBox confirm(QMessageBox::Question, QStringLiteral("删除笔记"),
                        QStringLiteral("将《%1》移入回收站？\n").arg(id) + references,
                        QMessageBox::Yes | QMessageBox::Cancel, this);
    confirm.setObjectName("deleteNoteDialog");
    confirm.setTextFormat(Qt::PlainText);
    QString details;
    for (qsizetype i = 0; i < sources.size() && i < 3; ++i) {
        details += QStringLiteral("•  %1\n").arg(confirm.fontMetrics().elidedText(
            sources.at(i), Qt::ElideMiddle, 280));
    }
    if (sources.size() > 3) details += QStringLiteral("另有 %1 篇\n").arg(sources.size() - 3);
    if (!details.isEmpty()) details += '\n';
    confirm.setInformativeText(details + QStringLiteral("附件和双链都会保留。\n恢复前，原来的双链将指向缺页。"));
    confirm.button(QMessageBox::Yes)->setText(QStringLiteral("移入回收站"));
    confirm.button(QMessageBox::Cancel)->setText(QStringLiteral("取消"));
    confirm.setDefaultButton(QMessageBox::Cancel);
    confirm.setEscapeButton(QMessageBox::Cancel);
    if (confirm.exec() != QMessageBox::Yes) return;
    const auto status = m_store.moveToTrash(target);
    if (!status.ok()) {
        reportError(QStringLiteral("删除失败"), status);
        return;
    }
    const QString focus = id == m_openNoteId ? QString() : m_openNoteId;
    refreshAfterChange(focus, QStringLiteral("《%1》已移入回收站，可从左下角恢复。").arg(id));
}

void MainWindow::showStartPage()
{
    if (m_openNoteId.isEmpty()) return;
    m_openNoteId.clear();
    m_savedEditorText.clear();
    m_diskText.clear();
    m_editor->setMarkdown({});
    m_editor->setEnabled(false);
    m_saveButton->setEnabled(false);
    m_workspace->removeTab(m_workspace->indexOf(m_editor));
    m_workspace->insertTab(0, createStartPage(), QStringLiteral("开始"));
    m_workspace->setCurrentIndex(0);
    updateBacklinks();
}

void MainWindow::refreshAfterChange(const p3::NoteId& preferredId, const QString& message)
{
    refreshSavedNotes(message, true);
    if (preferredId.isEmpty()) {
        showStartPage();
    } else {
        const auto loaded = m_store.loadNote(preferredId);
        if (!loaded.ok()) {
            showStartPage();
            reportError(QStringLiteral("操作已完成，重新打开笔记失败"), loaded.status);
        } else if (preferredId != m_openNoteId || m_diskText != loaded.value.markdown
                   || m_editor->markdown() != m_savedEditorText) {
            // A rename can change the text of the note being viewed.
            displayNote(loaded.value);
            m_editor->refreshPreview();
            if (m_snapshot.isCurrent()) statusBar()->showMessage(message);
        }
    }
    selectOpenNote();
}

void MainWindow::showTrash()
{
    const auto entries = m_store.listTrash();
    if (!entries.ok()) {
        reportError(QStringLiteral("无法打开回收站"), entries.status);
        return;
    }
    QDialog dialog(this);
    dialog.setObjectName("trashDialog");
    dialog.setMinimumWidth(420);
    dialog.setWindowTitle(QStringLiteral("回收站"));
    dialog.resize(480, 342);
    auto* column = new QVBoxLayout(&dialog);
    column->setContentsMargins(22, 18, 22, 20);
    column->setSpacing(12);
    auto* title = new QLabel(QStringLiteral("回收站   ·   %1 篇").arg(entries.value.size()), &dialog);
    title->setObjectName("trashTitle");
    column->addWidget(title);
    auto* hint = new QLabel(entries.value.isEmpty()
        ? QStringLiteral("回收站是空的。右键删除的笔记会保留在这里。")
        : QStringLiteral("按删除时间选择笔记，恢复时不会覆盖同名文件。"), &dialog);
    hint->setObjectName("trashHint");
    column->addWidget(hint);
    auto* list = new QListWidget(&dialog);
    list->setObjectName("trashList");
    list->setIconSize(QSize(22, 22));
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    for (const auto& entry : entries.value) {
        const auto stamp = entry.deletedAt.toLocalTime().toString("yyyy-MM-dd  HH:mm:ss");
        const auto text = list->fontMetrics().elidedText(entry.id, Qt::ElideMiddle, 305);
        auto* item = new QListWidgetItem(workspace::pageIcon(), text + "\n" + stamp, list);
        item->setToolTip(entry.id);
        item->setData(Qt::UserRole, entry.token);
    }
    if (list->count()) list->setCurrentRow(0);
    column->addWidget(list, 1);
    auto* buttons = new QHBoxLayout;
    auto* close = new QPushButton(QStringLiteral("关闭"), &dialog);
    close->setObjectName("closeTrash");
    auto* restore = new QPushButton(QStringLiteral("恢复笔记"), &dialog);
    restore->setObjectName("restoreButton");
    restore->setEnabled(list->count() > 0);
    buttons->addStretch();
    buttons->addWidget(close);
    buttons->addWidget(restore);
    column->addLayout(buttons);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(restore, &QPushButton::clicked, &dialog, &QDialog::accept);
    if (dialog.exec() != QDialog::Accepted || list->currentRow() < 0) return;
    const auto entry = entries.value.at(list->currentRow());
    if (!confirmLeaveNote()) return;
    const auto status = m_store.restoreNote(entry.token);
    if (!status.ok()) {
        reportError(QStringLiteral("恢复失败"), status);
        return;
    }
    refreshAfterChange(entry.id, QStringLiteral("已从回收站恢复《%1》。").arg(entry.id));
}

