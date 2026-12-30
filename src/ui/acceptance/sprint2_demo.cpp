#include "BacklinksPanel.h"
#include "GraphView.h"
#include "SearchPanel.h"
#include "noteditorpanel.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QFrame>
#include <QHash>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QPixmap>
#include <QStyle>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <QtTest/QtTest>

#include <cmath>

namespace {

const char *const kDemoStyle = R"QSS(
QWidget#sprint2DemoWindow {
    background-color: #E8EEF7;
}
QLabel#demoBadge {
    color: #1E3A8A;
    background-color: #DBEAFE;
    border: 1px solid #BFDBFE;
    border-radius: 11px;
    padding: 5px 12px;
    font-size: 12px;
    font-weight: bold;
}
QLabel#demoFlow {
    color: #52627A;
    font-size: 12px;
}
QLabel#demoCurrent {
    color: #0F3B66;
    background-color: #FFFFFF;
    border: 1px solid #C8D8EA;
    border-radius: 11px;
    padding: 5px 12px;
    font-size: 12px;
    font-weight: bold;
}
QLabel#demoReceipt {
    color: #475569;
    background-color: #FFFFFF;
    border: 1px solid #D5DFED;
    border-radius: 10px;
    padding: 10px 14px;
    font-size: 13px;
}
QLabel#demoReceipt[state="event"] {
    color: #166534;
    background-color: #F0FBF5;
    border-color: #B7E4CA;
    font-weight: bold;
}
QLabel#demoReceipt[state="error"] {
    color: #B42318;
    background-color: #FFF5F3;
    border-color: #F4B7AE;
    font-weight: bold;
}
QFrame#graphCard {
    background-color: #FFFFFF;
    border: 1px solid #D5DFED;
    border-radius: 14px;
}
QLabel#graphCardTitle {
    color: #10233F;
    font-size: 17px;
    font-weight: bold;
}
QLabel#graphCardHint {
    color: #60738A;
    font-size: 12px;
}
)QSS";

QString fixtureMarkdown(const QString &id)
{
    if (id == QStringLiteral("Qt入门")) {
        return QStringLiteral(
            "# 第一课\n\n"
            "学习如何处理队列中的事件。\n\n"
            "先看 [[事件循环]]，练习后再读 [[事件循环]]。\n"
            "还可以参考 [[信号槽]] 和 [[待补笔记]]。");
    }
    if (id == QStringLiteral("事件循环")) {
        return QStringLiteral("# 事件循环\n\n事件循环负责分发事件。");
    }
    if (id == QStringLiteral("信号槽")) {
        return QStringLiteral("# 信号槽\n\n继续阅读 [[事件循环]]。");
    }
    return {};
}

/*
 * B 第二轮独立 Mock 验收台：仅用三篇固定样例的副本模拟 C 的图和 D 的命中项，
 * 验证 SearchPanel、NoteEditorPanel::linkActivated、BacklinksPanel、GraphView 的信号闭环。
 * 它不是 A 的 MainWindow，不读写任何 Markdown 文件。
 */
class Sprint2DemoWindow final : public QWidget
{
public:
    explicit Sprint2DemoWindow(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("sprint2DemoWindow"));
        setWindowTitle(QStringLiteral("P3 知识库 · B 第二轮界面验收（S2-02 / S2-07 / S2-09）"));
        setMinimumSize(1280, 800);
        resize(1460, 880);
        setAttribute(Qt::WA_StyledBackground, true);
        setStyleSheet(QString::fromLatin1(kDemoStyle));

        m_noteOrder = {QStringLiteral("Qt入门"), QStringLiteral("事件循环"),
                       QStringLiteral("信号槽")};
        for (const QString &id : m_noteOrder) {
            m_notes.insert(id, p3::Note{id, id, fixtureMarkdown(id)});
        }
        m_graph.nodes = {
            {QStringLiteral("Qt入门"), QStringLiteral("Qt入门")},
            {QStringLiteral("事件循环"), QStringLiteral("事件循环")},
            {QStringLiteral("信号槽"), QStringLiteral("信号槽")}
        };
        m_graph.edges = {
            {QStringLiteral("Qt入门"), QStringLiteral("事件循环")},
            {QStringLiteral("Qt入门"), QStringLiteral("信号槽")},
            {QStringLiteral("信号槽"), QStringLiteral("事件循环")}
        };
        m_graph.missing = {
            {QStringLiteral("Qt入门"), QStringLiteral("待补笔记")}
        };

        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(22, 16, 22, 16);
        root->setSpacing(10);

        auto *topRow = new QHBoxLayout;
        topRow->setSpacing(12);
        auto *badge = new QLabel(QStringLiteral("P3 知识库 · B / Sprint 2 界面验收"), this);
        badge->setObjectName(QStringLiteral("demoBadge"));
        auto *flow = new QLabel(
            QStringLiteral("搜「队列」→ 打开 Qt入门 → 点击 [[事件循环]] → 反链回到 Qt入门 → 图谱打开 信号槽"),
            this);
        flow->setObjectName(QStringLiteral("demoFlow"));
        m_currentLabel = new QLabel(this);
        m_currentLabel->setObjectName(QStringLiteral("demoCurrent"));
        topRow->addWidget(badge);
        topRow->addWidget(flow);
        topRow->addStretch(1);
        topRow->addWidget(m_currentLabel);
        root->addLayout(topRow);

        auto *content = new QHBoxLayout;
        content->setSpacing(12);
        auto *sidebar = new QWidget(this);
        sidebar->setFixedWidth(350);
        auto *sidebarLayout = new QVBoxLayout(sidebar);
        sidebarLayout->setContentsMargins(0, 0, 0, 0);
        sidebarLayout->setSpacing(12);

        m_search = new SearchPanel(sidebar);
        m_backlinks = new BacklinksPanel(sidebar);
        sidebarLayout->addWidget(m_search, 3);
        sidebarLayout->addWidget(m_backlinks, 2);
        content->addWidget(sidebar);

        auto *right = new QVBoxLayout;
        right->setContentsMargins(0, 0, 0, 0);
        right->setSpacing(12);
        m_editor = new NoteEditorPanel(this);
        right->addWidget(m_editor, 5);

        m_graphCard = new QFrame(this);
        m_graphCard->setObjectName(QStringLiteral("graphCard"));
        auto *graphLayout = new QVBoxLayout(m_graphCard);
        graphLayout->setContentsMargins(14, 10, 14, 10);
        graphLayout->setSpacing(4);
        auto *graphHeader = new QHBoxLayout;
        auto *graphTitle = new QLabel(QStringLiteral("基础图谱"), m_graphCard);
        graphTitle->setObjectName(QStringLiteral("graphCardTitle"));
        auto *graphHint = new QLabel(
            QStringLiteral("固定圆形布局 · 节点保留输入顺序 · 点击节点发出真实 ID"), m_graphCard);
        graphHint->setObjectName(QStringLiteral("graphCardHint"));
        graphHeader->addWidget(graphTitle);
        graphHeader->addSpacing(8);
        graphHeader->addWidget(graphHint);
        graphHeader->addStretch(1);
        graphLayout->addLayout(graphHeader);
        m_graphView = new GraphView(m_graphCard);
        graphLayout->addWidget(m_graphView, 1);
        right->addWidget(m_graphCard, 3);
        content->addLayout(right, 1);
        root->addLayout(content, 1);

        m_receipt = new QLabel(this);
        m_receipt->setObjectName(QStringLiteral("demoReceipt"));
        m_receipt->setProperty("state", QStringLiteral("idle"));
        m_receipt->setTextFormat(Qt::PlainText);
        root->addWidget(m_receipt);

        connect(m_search, &SearchPanel::searchRequested,
                this, &Sprint2DemoWindow::handleSearch);
        connect(m_search, &SearchPanel::openRequested, this,
                [this](const p3::NoteId &id) {
                    openFrom(id, QStringLiteral("搜索结果"));
                });
        connect(m_editor, &NoteEditorPanel::linkActivated,
                this, &Sprint2DemoWindow::handleLink);
        connect(m_editor, &NoteEditorPanel::previewRefreshed, this,
                [this](const QString &markdown) {
                    statusMessage(QStringLiteral("预览已同步：%1 个字符").arg(markdown.size()),
                                  QStringLiteral("idle"));
                });
        connect(m_backlinks, &BacklinksPanel::openRequested, this,
                [this](const p3::NoteId &id) {
                    openFrom(id, QStringLiteral("反向链接"));
                });
        connect(m_graphView, &GraphView::openRequested, this,
                [this](const p3::NoteId &id) {
                    openFrom(id, QStringLiteral("图谱节点"));
                });

        m_graphView->setGraph(m_graph);
        setCurrentNote(QStringLiteral("Qt入门"));
        statusMessage(QStringLiteral("Mock 数据就绪：3 篇笔记、3 条有效边、1 条缺页；请从搜索开始。"),
                      QStringLiteral("idle"));
    }

    bool captureFlow(const QString &directory)
    {
        if (!QDir().mkpath(directory)) {
            return captureError(QStringLiteral("无法创建截图目录"));
        }
        QDir output(directory);
        auto *input = m_search->findChild<QLineEdit *>(QStringLiteral("searchInput"));
        auto *results = m_search->findChild<QListWidget *>(QStringLiteral("searchResults"));
        auto *preview = m_editor->findChild<QTextBrowser *>(QStringLiteral("markdownPreview"));
        auto *backlinkList = m_backlinks->findChild<QListWidget *>(QStringLiteral("backlinksList"));
        if (!input || !results || !preview || !backlinkList) {
            return captureError(QStringLiteral("找不到验收控件"));
        }

        // S2-02：输入“队列”后按回车，模拟 D 返回一条《Qt入门》。
        input->setText(QStringLiteral("队列"));
        settle();
        QTest::keyClick(input, Qt::Key_Return);
        settle();
        if (results->count() != 1) {
            return captureError(QStringLiteral("搜索结果不是 1 条"));
        }
        if (!grab(m_search, output.filePath(QStringLiteral("01_search_panel.png")))) {
            return false;
        }

        // 点击结果：SearchPanel 发 openRequested("Qt入门")，模拟 A 打开对应笔记。
        QTest::mouseClick(results->viewport(), Qt::LeftButton, Qt::NoModifier,
                          results->visualItemRect(results->item(0)).center());
        settle();
        if (m_currentId != QStringLiteral("Qt入门")) {
            return captureError(QStringLiteral("点击搜索结果未打开 Qt入门"));
        }
        if (!grab(this, output.filePath(QStringLiteral("02_open_from_search.png")))) {
            return false;
        }

        // S2-07：点击预览里第一处 [[事件循环]]，NoteEditorPanel 发原始标题。
        QPoint linkPoint;
        if (!anchorCenter(preview, QStringLiteral("[[事件循环]]"), 0, &linkPoint)) {
            return captureError(QStringLiteral("找不到可点击的 [[事件循环]]"));
        }
        QTest::mouseClick(preview->viewport(), Qt::LeftButton, Qt::NoModifier, linkPoint);
        settle();
        if (m_currentId != QStringLiteral("事件循环")) {
            return captureError(QStringLiteral("点击双链未打开事件循环"));
        }
        if (m_backlinks->sourceIds()
            != QStringList{QStringLiteral("Qt入门"), QStringLiteral("信号槽")}) {
            return captureError(QStringLiteral("事件循环反链不正确：")
                                + m_backlinks->sourceIds().join(QStringLiteral("|")));
        }
        if (!grab(this, output.filePath(QStringLiteral("03_link_event_loop_backlinks_graph.png")))) {
            return false;
        }
        if (!grab(m_backlinks, output.filePath(QStringLiteral("04_backlinks_panel.png")))) {
            return false;
        }

        // 从反链点击 Qt入门，回到来源笔记。
        if (backlinkList->count() < 1) {
            return captureError(QStringLiteral("反链列表为空"));
        }
        QTest::mouseClick(backlinkList->viewport(), Qt::LeftButton, Qt::NoModifier,
                          backlinkList->visualItemRect(backlinkList->item(0)).center());
        settle();
        if (m_currentId != QStringLiteral("Qt入门")) {
            return captureError(QStringLiteral("点击反链未回到 Qt入门"));
        }
        if (!grab(this, output.filePath(QStringLiteral("05_backlink_returns_qt_intro.png")))) {
            return false;
        }

        // S2-09：点击图谱节点《信号槽》，图信号返回真实 ID 并打开。
        const QPoint nodePoint =
            m_graphView->mapFromScene(m_graphView->nodePosition(QStringLiteral("信号槽")));
        QTest::mouseClick(m_graphView->viewport(), Qt::LeftButton, Qt::NoModifier, nodePoint);
        settle();
        if (m_currentId != QStringLiteral("信号槽")) {
            return captureError(QStringLiteral("点击图谱节点未发出信号槽 ID"));
        }
        if (!grab(this, output.filePath(QStringLiteral("06_graph_node_click_signal_slot.png")))) {
            return false;
        }
        if (!grab(m_graphCard, output.filePath(QStringLiteral("07_graph_panel.png")))) {
            return false;
        }

        // 额外验证：增加一个孤立笔记仍必须画出来（固定圆形布局）。
        p3::LinkGraph withIsolated = m_graph;
        withIsolated.nodes.append(
            {QStringLiteral("孤立笔记"), QStringLiteral("孤立笔记")});
        m_graphView->setGraph(withIsolated);
        settle();
        if (!grab(m_graphCard, output.filePath(QStringLiteral("08_graph_isolated_note.png")))) {
            return false;
        }
        m_graphView->setGraph(m_graph);
        settle();
        return true;
    }

private:
    static void settle()
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
        QTest::qWait(80);
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    }

    bool captureError(const QString &message)
    {
        QTextStream(stderr) << "capture error: " << message.toUtf8().constData() << '\n';
        return false;
    }

    bool grab(QWidget *widget, const QString &path)
    {
        settle();
        const QPixmap image = widget->grab();
        if (image.isNull() || !image.save(path, "PNG")) {
            QTextStream(stderr) << "failed to save: " << QFileInfo(path).fileName().toUtf8().constData()
                                << '\n';
            return false;
        }
        QTextStream(stdout) << "saved " << QFileInfo(path).fileName().toUtf8().constData()
                            << " " << image.width() << "x" << image.height() << '\n';
        return true;
    }

    void statusMessage(const QString &text, const QString &state)
    {
        m_receipt->setText(QStringLiteral("主程序回执：") + text);
        m_receipt->setProperty("state", state);
        m_receipt->style()->unpolish(m_receipt);
        m_receipt->style()->polish(m_receipt);
        m_receipt->update();
    }

    bool setCurrentNote(const p3::NoteId &id)
    {
        if (!m_notes.contains(id)) {
            return false;
        }
        m_currentId = id;
        m_currentLabel->setText(QStringLiteral("当前笔记：%1").arg(id));
        m_editor->setMarkdown(m_notes.value(id).markdown);
        m_editor->refreshPreview();
        m_backlinks->setBacklinks(id, m_graph);
        return true;
    }

    void openFrom(const p3::NoteId &id, const QString &source)
    {
        if (!setCurrentNote(id)) {
            statusMessage(QStringLiteral("openRequested(\"%1\") ← %2：目标不存在")
                              .arg(id, source),
                          QStringLiteral("error"));
            return;
        }
        statusMessage(QStringLiteral("openRequested(\"%1\") ← %2成功；上层继续走 openNote(id)")
                          .arg(id, source),
                      QStringLiteral("event"));
    }

    void handleLink(const QString &title)
    {
        if (!m_notes.contains(title)) {
            statusMessage(QStringLiteral("linkActivated(\"%1\") → 缺页，保留当前正文（提示由 A 负责）")
                              .arg(title),
                          QStringLiteral("error"));
            return;
        }
        setCurrentNote(title);
        statusMessage(QStringLiteral("linkActivated(\"%1\") → 模拟 A 解析为真实 ID 并打开成功")
                          .arg(title),
                      QStringLiteral("event"));
    }

    void handleSearch(const QString &query)
    {
        const QString key = query.trimmed();
        if (key.isEmpty()) {
            m_search->setResults({});
            statusMessage(QStringLiteral("searchRequested(\"\") → 清空当前查询与旧结果"),
                          QStringLiteral("idle"));
            return;
        }
        QList<p3::SearchHit> hits;
        // 仅验收界面的模拟检索：标题命中优先，其次正文包含。真实匹配由 D 负责。
        for (const QString &id : m_noteOrder) {
            const p3::Note note = m_notes.value(id);
            if (note.title.contains(key, Qt::CaseInsensitive)) {
                hits.append({note.id, note.title, firstBodyLine(note.markdown)});
            }
        }
        for (const QString &id : m_noteOrder) {
            const p3::Note note = m_notes.value(id);
            if (!note.title.contains(key, Qt::CaseInsensitive)
                && note.markdown.contains(key, Qt::CaseInsensitive)) {
                hits.append({note.id, note.title, matchingLine(note.markdown, key)});
            }
        }
        m_search->setResults(hits);
        statusMessage(QStringLiteral("searchRequested(\"%1\") → 模拟 D 返回 %2 条命中")
                          .arg(key)
                          .arg(hits.size()),
                      hits.isEmpty() ? QStringLiteral("idle") : QStringLiteral("event"));
    }

    static QString firstBodyLine(const QString &markdown)
    {
        for (const QString &line : markdown.split(QLatin1Char('\n'))) {
            const QString text = line.trimmed();
            if (!text.isEmpty() && !text.startsWith(QLatin1Char('#'))) {
                return text;
            }
        }
        return {};
    }

    static QString matchingLine(const QString &markdown, const QString &key)
    {
        for (const QString &line : markdown.split(QLatin1Char('\n'))) {
            if (line.contains(key, Qt::CaseInsensitive)) {
                return line.trimmed();
            }
        }
        return firstBodyLine(markdown);
    }

    static bool anchorCenter(QTextBrowser *preview, const QString &token, int occurrence,
                             QPoint *center)
    {
        const QString text = preview->document()->toPlainText();
        int position = -1;
        for (int i = 0; i <= occurrence; ++i) {
            position = text.indexOf(token, position + 1);
            if (position < 0) {
                return false;
            }
        }
        QTextCursor cursor(preview->document());
        cursor.setPosition(position + 2);
        if (!cursor.charFormat().isAnchor()) {
            return false;
        }
        *center = preview->cursorRect(cursor).center();
        return true;
    }

    QStringList m_noteOrder;
    QHash<QString, p3::Note> m_notes;
    p3::LinkGraph m_graph;
    QString m_currentId;
    SearchPanel *m_search = nullptr;
    BacklinksPanel *m_backlinks = nullptr;
    NoteEditorPanel *m_editor = nullptr;
    QFrame *m_graphCard = nullptr;
    GraphView *m_graphView = nullptr;
    QLabel *m_currentLabel = nullptr;
    QLabel *m_receipt = nullptr;
};

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("P3BSprint2Demo"));
    QApplication::setOrganizationName(QStringLiteral("P3KnowledgeBase"));
    QString captureDirectory;
    const QStringList arguments = QApplication::arguments();
    const int captureIndex = arguments.indexOf(QStringLiteral("--capture"));
    if (captureIndex >= 0 && captureIndex + 1 < arguments.size()) {
        captureDirectory = arguments.at(captureIndex + 1);
    }

    Sprint2DemoWindow window;
    window.show();
    if (!captureDirectory.isEmpty()) {
        QTimer::singleShot(500, &window, [&window, &app, captureDirectory]() {
            const bool ok = window.captureFlow(captureDirectory);
            QCoreApplication::exit(ok ? 0 : 2);
        });
    }
    return app.exec();
}
