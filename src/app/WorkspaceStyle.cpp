#include "WorkspaceStyle.h"
#include <QPainter>
#include <QPainterPath>

namespace workspace {
QIcon notebookIcon()
{
    QPixmap image(128, 128);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#245cda"));
    p.drawRoundedRect(0, 0, 128, 128, 32, 32);
    p.setBrush(Qt::white);
    p.drawRoundedRect(32, 24, 68, 80, 9, 9);
    p.setPen(QPen(QColor("#245cda"), 5, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(48, 25, 48, 102);
    p.drawLine(63, 44, 85, 44);
    p.drawLine(63, 59, 77, 59);
    p.end();
    return QIcon(image);
}

QIcon pageIcon()
{
    QPixmap image(64, 64);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#6584ae"), 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QPainterPath page;
    page.moveTo(14, 6);
    page.lineTo(39, 6);
    page.lineTo(51, 18);
    page.lineTo(51, 58);
    page.lineTo(14, 58);
    page.closeSubpath();
    p.drawPath(page);
    p.drawLine(24, 28, 41, 28);
    p.drawLine(24, 40, 36, 40);
    p.end();
    return QIcon(image);
}

QString styleSheet()
{
    return QString::fromLatin1(R"QSS(
QMainWindow { background: #F4F7FC; }
QWidget#librarySidebar { background: white; border-right: 1px solid #DBE4F2; }
QLabel#libraryName { color: #132F52; font-size: 18px; font-weight: bold; }
QLabel#noteTotal { color: #526581; font-size: 13px; }
QLabel#startTitle { color: #142F53; font-size: 24px; font-weight: bold; }
QLabel#startCaption { color: #576E8D; font-size: 14px; }
QWidget#startPage { background: #FFFFFF; border: 1px solid #DCE5F2; border-radius: 14px; }
QPushButton#newNoteButton, QPushButton#startCreate, QPushButton#saveNoteButton, QPushButton#retrySnapshotButton {
    background: #245CDA; color: white; font-size: 14px; font-weight: bold;
    border: 1px solid #245CDA; padding: 8px 14px; border-radius: 8px;
}
QPushButton#newNoteButton:hover, QPushButton#startCreate:hover { background: #164CC1; }
QPushButton#saveNoteButton { color: #1D4ED8; background: white; border-color: #BDD0EF; }
QPushButton#saveNoteButton:hover { background: #EEF5FF; }
QPushButton#saveNoteButton:disabled { color: #8396AF; border-color: #DAE3EF; background: #F4F7FC; }
QPushButton#trashButton, QPushButton#closeTrash, QPushButton#restoreButton {
    background: #F4F7FC; color: #244362; font-size: 14px;
    border: 1px solid #DAE3EF; padding: 8px 16px; border-radius: 8px;
}
QPushButton#trashButton:hover, QPushButton#closeTrash:hover { background: #E9F0FB; color: #144FC4; }
QPushButton#restoreButton { background: #245CDA; color: white; border-color: #245CDA; }
QPushButton#restoreButton:hover { background: #164CC1; }
QPushButton#restoreButton:disabled { background: #DFE6F1; color: #677E9F; border-color: #DFE6F1; }
QMenu#noteMenu { background: white; color: #203553; border: 1px solid #CFDCED; padding: 5px; }
QMenu#noteMenu::item { padding: 8px 18px; border-radius: 4px; font-size: 14px; }
QMenu#noteMenu::item:selected { background: #E8F0FF; color: #164BBB; }
QInputDialog#renameNoteDialog, QMessageBox#deleteNoteDialog { background: white; }
QInputDialog#renameNoteDialog QLabel, QMessageBox#deleteNoteDialog QLabel {
    font-size: 14px; color: #203553; padding: 5px;
}
QInputDialog#renameNoteDialog QLineEdit {
    font-size: 15px; color: #162F54; background: white; border: 1px solid #7AA2F4;
    padding: 7px; border-radius: 6px; selection-background-color: #245CDA;
}
QInputDialog#renameNoteDialog QPushButton, QMessageBox#deleteNoteDialog QPushButton {
    color: #204572; background: #F4F7FC; border: 1px solid #D2DFF3; font-size: 14px;
    padding: 7px 14px; border-radius: 7px;
}
QInputDialog#renameNoteDialog QPushButton:default, QMessageBox#deleteNoteDialog QPushButton:default {
    color: white; background: #245CDA; border-color: #245CDA;
}
QInputDialog#renameNoteDialog QPushButton:hover, QMessageBox#deleteNoteDialog QPushButton:hover {
    color: #164BBB; background: #E8F0FF;
}
QDialog#trashDialog { background: white; }
QDialog#trashDialog QLabel#trashTitle { color: #132F52; font-size: 19px; font-weight: bold; }
QDialog#trashDialog QLabel#trashHint { color: #526581; font-size: 13px; }
QListWidget#trashList { background: #F8FAFD; border: 1px solid #DCE5F2; border-radius: 9px;
    color: #203553; font-size: 14px; outline: none; padding: 5px; }
QListWidget#trashList::item { border-radius: 6px; padding: 9px; }
QListWidget#trashList::item:hover { background: #F0F5FE; }
QListWidget#trashList::item:selected { background: #E4EFFF; color: #164BBB; }
QTabWidget::pane { background: transparent; border: 0; margin-top: 8px; }
QTabBar::tab {
    border: 0; border-bottom: 2px solid transparent; padding: 9px 16px;
    background: transparent; color: #5A6E8C; font-size: 14px;
}
QTabBar::tab:hover { background: #EAF2FF; }
QTabBar::tab:selected { color: #1D4ED8; font-weight: bold; border-bottom-color: #2563EB; }
QListWidget#noteList {
    background: white; color: #203553; border: 0; outline: none;
    font-size: 14px;
}
QListWidget#noteList::item { padding: 10px 9px; border-radius: 7px; margin: 2px 0; }
QListWidget#noteList::item:hover { background: #F2F6FC; }
QListWidget#noteList::item:selected { color: #164BBB; background: #E8F0FF; }
QStatusBar {
    color: #4D6281; background: white; border-top: 1px solid #DFE7F3;
    font-size: 12px; padding: 4px 8px;
}
QStatusBar::item { border: 0; }
QLabel#shortcuts { color: #64748B; font-size: 12px; }
QSplitter#librarySplit::handle { background: #F4F7FC; }
QGraphicsView#noteGraphView { border: 1px solid #D5DFED; border-radius: 12px; }
)QSS");
}
} // namespace workspace
