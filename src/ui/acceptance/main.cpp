#include "mocknote.h"
#include "noteditorpanel.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFont>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyle>
#include <QTextCursor>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

namespace {

const char *const kWindowStyle = R"QSS(
QWidget#acceptanceWindow {
    background-color: #E8EEF7;
}
QLabel#contextBadge {
    color: #1E3A8A;
    background-color: #DBEAFE;
    border: 1px solid #BFDBFE;
    border-radius: 11px;
    padding: 5px 12px;
    font-size: 12px;
    font-weight: bold;
}
QLabel#contextScope {
    color: #51627A;
    font-size: 12px;
}
QLabel#handoffReceiptLabel {
    color: #475569;
    background-color: #FFFFFF;
    border: 1px solid #D5DFED;
    border-radius: 10px;
    padding: 11px 14px;
    font-size: 13px;
}
QLabel#handoffReceiptLabel[received="true"] {
    color: #166534;
    background-color: #F0FBF5;
    border: 1px solid #B7E4CA;
    font-weight: bold;
}
)QSS";

/*
 * 独立验收样例：只负责给 NoteEditorPanel 一条 Mock 笔记，并模拟主程序
 * 接收 previewRefreshed() 的信号。它不是 A 的主窗口，也不访问存储。
 */
class AcceptanceWindow final : public QWidget
{
public:
    explicit AcceptanceWindow(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("acceptanceWindow"));
        setWindowTitle(QStringLiteral("P3 知识库 · B 编辑与预览验收（S1-02）"));
        setMinimumSize(940, 620);
        resize(1240, 780);
        setAttribute(Qt::WA_StyledBackground, true);
        setStyleSheet(QString::fromLatin1(kWindowStyle));

        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(24, 18, 24, 18);
        root->setSpacing(12);

        auto *contextRow = new QHBoxLayout;
        contextRow->setSpacing(12);
        auto *badge = new QLabel(
            QStringLiteral("P3 知识库 · B / S1-02 编辑与预览"), this);
        badge->setObjectName(QStringLiteral("contextBadge"));
        auto *scope = new QLabel(
            QStringLiteral("实现 p3::NoteEditor · Mock 独立验收 · 不访问存储、图谱或主窗口装配"), this);
        scope->setObjectName(QStringLiteral("contextScope"));
        contextRow->addWidget(badge);
        contextRow->addStretch(1);
        contextRow->addWidget(scope);
        root->addLayout(contextRow);

        m_panel = new NoteEditorPanel(this);
        root->addWidget(m_panel, 1);

        m_receipt = new QLabel(
            QStringLiteral("主程序接口回执：尚未收到预览正文（请点击“刷新预览”）"), this);
        m_receipt->setObjectName(QStringLiteral("handoffReceiptLabel"));
        m_receipt->setProperty("received", false);
        m_receipt->setTextFormat(Qt::PlainText);
        root->addWidget(m_receipt);

        connect(m_panel, &NoteEditorPanel::previewRefreshed, this,
                [this](const QString &markdown) {
                    const QString firstLine =
                        markdown.section(QLatin1Char('\n'), 0, 0);
                    m_receipt->setText(
                        QStringLiteral("主程序接口回执：已收到当前正文（%1 个字符）· 首行 %2")
                            .arg(markdown.size())
                            .arg(firstLine));
                    m_receipt->setProperty("received", true);
                    m_receipt->style()->unpolish(m_receipt);
                    m_receipt->style()->polish(m_receipt);
                    m_receipt->update();
                });

        m_panel->setMarkdown(P3Acceptance::mockMarkdown());
    }

    bool captureFlow(const QString &outputDirectory)
    {
        if (!QDir().mkpath(outputDirectory)) {
            QTextStream(stderr) << "cannot create capture directory\n";
            return false;
        }
        QDir output(outputDirectory);

        if (!snapshot(output.filePath(QStringLiteral("01_mock_loaded.png")))) {
            return false;
        }

        auto *refresh = m_panel->findChild<QPushButton *>(
            QStringLiteral("refreshPreviewButton"));
        auto *editor = m_panel->findChild<QPlainTextEdit *>(
            QStringLiteral("noteEditor"));
        if (!refresh || !editor) {
            QTextStream(stderr) << "acceptance widgets not found\n";
            return false;
        }

        // 第二步：点击真实的“刷新预览”按钮，右侧出现标题和列表。
        refresh->click();
        settle();
        if (!m_receipt->property("received").toBool()) {
            QTextStream(stderr) << "main-program receipt was not received\n";
            return false;
        }
        if (!snapshot(output.filePath(QStringLiteral("02_preview_refreshed.png")))) {
            return false;
        }

        // 第三步：只改标题，不点刷新；旧的预览应保留，“待刷新”提示出现。
        QTextCursor cursor = editor->textCursor();
        cursor.setPosition(0);
        cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        editor->setTextCursor(cursor);
        cursor.insertText(QStringLiteral("# Qt 实训"));
        settle();
        if (!m_panel->isPreviewPending()) {
            QTextStream(stderr) << "edited title was not marked as pending\n";
            return false;
        }
        if (!snapshot(output.filePath(QStringLiteral("03_title_edited.png")))) {
            return false;
        }

        // 第四步：再次点击预览，右侧同步为新标题，主程序收到新正文。
        refresh->click();
        settle();
        if (m_panel->isPreviewPending()) {
            QTextStream(stderr) << "preview did not synchronize after refresh\n";
            return false;
        }
        if (!snapshot(output.filePath(QStringLiteral("04_title_preview_refreshed.png")))) {
            return false;
        }

        return true;
    }

private:
    static void settle()
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 80);
        QCoreApplication::processEvents(QEventLoop::AllEvents, 80);
    }

    bool snapshot(const QString &path)
    {
        settle();
        const QPixmap image = grab();
        if (image.isNull() || !image.save(path, "PNG")) {
            QTextStream(stderr) << "failed to save screenshot: "
                                << QDir(path).dirName().toUtf8().constData() << "\n";
            return false;
        }
        QTextStream(stdout) << "saved " << QDir(path).dirName().toUtf8().constData()
                            << " " << image.width() << "x" << image.height() << "\n";
        return true;
    }

    NoteEditorPanel *m_panel = nullptr;
    QLabel *m_receipt = nullptr;
};

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("P3BSprint1Acceptance"));
    QApplication::setOrganizationName(QStringLiteral("P3KnowledgeBase"));

    QString captureDirectory;
    const QStringList arguments = QApplication::arguments();
    const int captureIndex = arguments.indexOf(QStringLiteral("--capture"));
    if (captureIndex >= 0 && captureIndex + 1 < arguments.size()) {
        captureDirectory = arguments.at(captureIndex + 1);
    }

    AcceptanceWindow window;
    window.show();

    if (!captureDirectory.isEmpty()) {
        QTimer::singleShot(450, &window, [&window, &app, captureDirectory]() {
            const bool ok = window.captureFlow(captureDirectory);
            QCoreApplication::exit(ok ? 0 : 2);
        });
    }

    return app.exec();
}
