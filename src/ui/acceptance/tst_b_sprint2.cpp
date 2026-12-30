#include "BacklinksPanel.h"
#include "GraphView.h"
#include "SearchPanel.h"
#include "noteditorpanel.h"

#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSignalSpy>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextDocument>
#include <QtTest/QtTest>

#include <cmath>

namespace {

p3::LinkGraph fixtureGraph()
{
    p3::LinkGraph graph;
    graph.nodes = {
        {QStringLiteral("Qt入门"), QStringLiteral("Qt入门")},
        {QStringLiteral("事件循环"), QStringLiteral("事件循环")},
        {QStringLiteral("信号槽"), QStringLiteral("信号槽")}
    };
    graph.edges = {
        {QStringLiteral("Qt入门"), QStringLiteral("事件循环")},
        {QStringLiteral("Qt入门"), QStringLiteral("信号槽")},
        {QStringLiteral("信号槽"), QStringLiteral("事件循环")}
    };
    graph.missing = {
        {QStringLiteral("Qt入门"), QStringLiteral("待补笔记")}
    };
    return graph;
}

QString fixtureQtIntro()
{
    return QStringLiteral(
        "# 第一课\n\n"
        "学习如何处理队列中的事件。\n\n"
        "先看 [[事件循环]]，练习后再读 [[事件循环]]。\n"
        "还可以参考 [[信号槽]] 和 [[待补笔记]]。");
}

bool anchorCenter(QTextBrowser *preview, const QString &token, int occurrence,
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
    cursor.setPosition(position + 1); // 落在 token 内，charFormat 带锚点。
    if (!cursor.charFormat().isAnchor() || center == nullptr) {
        return false;
    }
    *center = preview->cursorRect(cursor).center();
    return true;
}

} // namespace

class TestBSprint2 : public QObject
{
    Q_OBJECT

private slots:
    void searchEnterAndButtonEmitOnceAndClickReturnsRealId();
    void searchReplacesResultsAndClearsOldHitsOnEmptyInput();
    void searchErrorClearsResults();
    void editorPreviewLinksKeepBracketsAndEmitRawTitle();
    void backlinksFilterDeduplicateAndEmitSourceId();
    void backlinksEmptyStateForNoteWithoutIncomingEdges();
    void graphDrawsAllNodesIncludingIsolatedAndFixedCircle();
    void graphNodeClickEmitsRealId();
};

void TestBSprint2::searchEnterAndButtonEmitOnceAndClickReturnsRealId()
{
    SearchPanel panel;
    panel.resize(360, 480);
    panel.show();
    QTest::qWait(30);

    auto *input = panel.findChild<QLineEdit *>(QStringLiteral("searchInput"));
    auto *button = panel.findChild<QPushButton *>(QStringLiteral("searchButton"));
    auto *results = panel.findChild<QListWidget *>(QStringLiteral("searchResults"));
    QVERIFY(input);
    QVERIFY(button);
    QVERIFY(results);

    QSignalSpy queried(&panel, &SearchPanel::searchRequested);
    QSignalSpy opened(&panel, &SearchPanel::openRequested);
    input->setText(QStringLiteral("队列"));

    QTest::keyClick(input, Qt::Key_Return);
    QCOMPARE(queried.count(), 1);
    QCOMPARE(queried.takeFirst().at(0).toString(), QStringLiteral("队列"));
    QCOMPARE(opened.count(), 0);

    const p3::SearchHit hit{
        QStringLiteral("Qt入门"), QStringLiteral("Qt入门"),
        QStringLiteral("学习如何处理队列中的事件。")
    };
    panel.setResults({hit});
    QCOMPARE(results->count(), 1);
    QCOMPARE(results->item(0)->data(Qt::AccessibleTextRole).toString(),
             QStringLiteral("Qt入门"));
    QCOMPARE(results->item(0)->data(Qt::UserRole + 1).toString(), QStringLiteral("Qt入门"));
    QCOMPARE(results->item(0)->data(Qt::UserRole).toString(), QStringLiteral("Qt入门"));
    QWidget *card = results->itemWidget(results->item(0));
    QVERIFY(card);
    auto *snippet = card->findChild<QLabel *>(QStringLiteral("searchResultSnippet"));
    QVERIFY(snippet);
    QVERIFY(snippet->text().contains(QStringLiteral("队列")));

    QTest::mouseClick(results->viewport(), Qt::LeftButton, Qt::NoModifier,
                      results->visualItemRect(results->item(0)).center());
    QCOMPARE(opened.count(), 1);
    QCOMPARE(opened.takeFirst().at(0).toString(), QStringLiteral("Qt入门"));

    // 按钮路径：只产生一次 searchRequested；同一个面板可连续查询。
    QTest::mouseClick(button, Qt::LeftButton);
    QCOMPARE(queried.count(), 1);
    QCOMPARE(queried.takeFirst().at(0).toString(), QStringLiteral("队列"));
    QCOMPARE(opened.count(), 0);
}

void TestBSprint2::searchReplacesResultsAndClearsOldHitsOnEmptyInput()
{
    SearchPanel panel;
    auto *input = panel.findChild<QLineEdit *>(QStringLiteral("searchInput"));
    auto *results = panel.findChild<QListWidget *>(QStringLiteral("searchResults"));
    auto *empty = panel.findChild<QLabel *>(QStringLiteral("searchEmptyLabel"));
    QVERIFY(input);
    QVERIFY(results);
    QVERIFY(empty);
    input->setText(QStringLiteral("事件"));

    panel.setResults({
        {QStringLiteral("Qt入门"), QStringLiteral("Qt入门"), QStringLiteral("处理队列中的事件")},
        {QStringLiteral("事件循环"), QStringLiteral("事件循环"), QStringLiteral("事件循环负责分发事件")}
    });
    QCOMPARE(results->count(), 2);

    // 第二次 setResults 必须整体替换，不是追加。
    panel.setResults({
        {QStringLiteral("事件循环"), QStringLiteral("事件循环"), QStringLiteral("事件循环负责分发事件")}
    });
    QCOMPARE(results->count(), 1);
    QCOMPARE(results->item(0)->data(Qt::UserRole).toString(), QStringLiteral("事件循环"));

    QSignalSpy queried(&panel, &SearchPanel::searchRequested);
    input->clear();
    QCOMPARE(queried.count(), 1);
    QCOMPARE(queried.takeFirst().at(0).toString(), QString());
    QCOMPARE(results->count(), 0);
    QVERIFY(results->isHidden());
    QVERIFY(!empty->isHidden());
    QVERIFY(empty->text().contains(QStringLiteral("输入关键词")));

    // 空查询也可提交，仅发一次空字符串，不残留旧结果。
    auto *button = panel.findChild<QPushButton *>(QStringLiteral("searchButton"));
    QVERIFY(button);
    QTest::mouseClick(button, Qt::LeftButton);
    QCOMPARE(queried.count(), 1);
    QCOMPARE(queried.takeFirst().at(0).toString(), QString());
    QCOMPARE(results->count(), 0);
}

void TestBSprint2::searchErrorClearsResults()
{
    SearchPanel panel;
    auto *input = panel.findChild<QLineEdit *>(QStringLiteral("searchInput"));
    auto *results = panel.findChild<QListWidget *>(QStringLiteral("searchResults"));
    auto *empty = panel.findChild<QLabel *>(QStringLiteral("searchEmptyLabel"));
    auto *feedback = panel.findChild<QLabel *>(QStringLiteral("searchFeedbackLabel"));
    QVERIFY(input);
    QVERIFY(results);
    QVERIFY(empty);
    QVERIFY(feedback);
    input->setText(QStringLiteral("队列"));
    panel.setResults({
        {QStringLiteral("Qt入门"), QStringLiteral("Qt入门"), QStringLiteral("处理队列中的事件")}
    });
    QCOMPARE(results->count(), 1);

    panel.showError(QStringLiteral("搜索索引暂不可用"));
    QCOMPARE(results->count(), 0);
    QVERIFY(results->isHidden());
    QVERIFY(!empty->isHidden());
    QCOMPARE(empty->text(), QStringLiteral("搜索索引暂不可用"));
    QCOMPARE(feedback->property("state").toString(), QStringLiteral("error"));

    panel.setResults({});
    QCOMPARE(results->count(), 0);
    QVERIFY(empty->text().contains(QStringLiteral("没有找到")));
    QCOMPARE(feedback->text(), QStringLiteral("找到 0 条笔记"));
}

void TestBSprint2::editorPreviewLinksKeepBracketsAndEmitRawTitle()
{
    NoteEditorPanel panel;
    panel.resize(1100, 650);
    panel.show();
    QTest::qWait(30);
    auto *preview = panel.findChild<QTextBrowser *>(QStringLiteral("markdownPreview"));
    QVERIFY(preview);

    panel.setMarkdown(fixtureQtIntro());
    panel.refreshPreview();
    QTest::qWait(20);
    const QString plain = preview->toPlainText();
    QCOMPARE(plain.count(QStringLiteral("[[事件循环]]")), 2);
    QVERIFY(plain.contains(QStringLiteral("[[信号槽]]")));
    QVERIFY(plain.contains(QStringLiteral("[[待补笔记]]")));

    QPoint firstPoint;
    QVERIFY(anchorCenter(preview, QStringLiteral("[[事件循环]]"), 0, &firstPoint));
    QPoint secondPoint;
    QVERIFY(anchorCenter(preview, QStringLiteral("[[事件循环]]"), 1, &secondPoint));
    QPoint missingPoint;
    QVERIFY(anchorCenter(preview, QStringLiteral("[[待补笔记]]"), 0, &missingPoint));

    QSignalSpy links(&panel, &NoteEditorPanel::linkActivated);
    QTest::mouseClick(preview->viewport(), Qt::LeftButton, Qt::NoModifier, firstPoint);
    QCOMPARE(links.count(), 1);
    QCOMPARE(links.takeFirst().at(0).toString(), QStringLiteral("事件循环"));

    QTest::mouseClick(preview->viewport(), Qt::LeftButton, Qt::NoModifier, secondPoint);
    QCOMPARE(links.count(), 1);
    QCOMPARE(links.takeFirst().at(0).toString(), QStringLiteral("事件循环"));

    // 缺页也回传原始标题；真实 ID 解析和缺页提示不属于 B。
    QTest::mouseClick(preview->viewport(), Qt::LeftButton, Qt::NoModifier, missingPoint);
    QCOMPARE(links.count(), 1);
    QCOMPARE(links.takeFirst().at(0).toString(), QStringLiteral("待补笔记"));
    QVERIFY(panel.markdown().contains(QStringLiteral("[[事件循环]]")));

    // 非链接正文点击不产生信号。
    QTextCursor plainCursor(preview->document());
    plainCursor.setPosition(plain.indexOf(QStringLiteral("学习如何")) + 1);
    const QPoint plainPoint = preview->cursorRect(plainCursor).center();
    QTest::mouseClick(preview->viewport(), Qt::LeftButton, Qt::NoModifier, plainPoint);
    QCOMPARE(links.count(), 0);

    // 回归：槽函数收到 linkActivated 后立即刷新预览，标题实参必须保持有效。
    QString titleInsideSlot;
    QObject::connect(&panel, &NoteEditorPanel::linkActivated, &panel,
                     [&](const QString &title) {
                         titleInsideSlot = title;
                         panel.refreshPreview();
                     });
    QPoint survivePoint;
    QVERIFY(anchorCenter(preview, QStringLiteral("[[信号槽]]"), 0, &survivePoint));
    QTest::mouseClick(preview->viewport(), Qt::LeftButton, Qt::NoModifier, survivePoint);
    QCOMPARE(titleInsideSlot, QStringLiteral("信号槽"));
    QCOMPARE(links.count(), 1);
    QCOMPARE(links.takeFirst().at(0).toString(), QStringLiteral("信号槽"));
}

void TestBSprint2::backlinksFilterDeduplicateAndEmitSourceId()
{
    BacklinksPanel panel;
    panel.resize(380, 320);
    panel.show();
    QTest::qWait(30);
    auto *list = panel.findChild<QListWidget *>(QStringLiteral("backlinksList"));
    auto *count = panel.findChild<QLabel *>(QStringLiteral("backlinksCountLabel"));
    QVERIFY(list);
    QVERIFY(count);

    p3::LinkGraph graph = fixtureGraph();
    graph.edges.append({QStringLiteral("Qt入门"), QStringLiteral("事件循环")});
    panel.setBacklinks(QStringLiteral("事件循环"), graph);
    QCOMPARE(panel.sourceIds(),
             (QStringList{QStringLiteral("Qt入门"), QStringLiteral("信号槽")}));
    QCOMPARE(list->count(), 2);
    QCOMPARE(count->text(), QStringLiteral("2 条"));
    QCOMPARE(list->item(0)->data(Qt::UserRole).toString(), QStringLiteral("Qt入门"));
    QCOMPARE(list->item(1)->data(Qt::UserRole).toString(), QStringLiteral("信号槽"));

    QSignalSpy opened(&panel, &BacklinksPanel::openRequested);
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier,
                      list->visualItemRect(list->item(0)).center());
    QCOMPARE(opened.count(), 1);
    QCOMPARE(opened.takeFirst().at(0).toString(), QStringLiteral("Qt入门"));

    panel.setBacklinks(QStringLiteral("信号槽"), graph);
    QCOMPARE(panel.sourceIds(), QStringList{QStringLiteral("Qt入门")});
    panel.setBacklinks(QStringLiteral("Qt入门"), graph);
    QVERIFY(panel.sourceIds().isEmpty());
}

void TestBSprint2::backlinksEmptyStateForNoteWithoutIncomingEdges()
{
    BacklinksPanel panel;
    auto *list = panel.findChild<QListWidget *>(QStringLiteral("backlinksList"));
    auto *empty = panel.findChild<QLabel *>(QStringLiteral("backlinksEmptyLabel"));
    auto *current = panel.findChild<QLabel *>(QStringLiteral("backlinksCurrentLabel"));
    QVERIFY(list);
    QVERIFY(empty);
    QVERIFY(current);

    panel.setBacklinks(QStringLiteral("Qt入门"), fixtureGraph());
    QVERIFY(panel.sourceIds().isEmpty());
    QCOMPARE(list->count(), 0);
    QVERIFY(list->isHidden());
    QVERIFY(!empty->isHidden());
    QVERIFY(empty->text().contains(QStringLiteral("没有反向链接")));
    QVERIFY(current->text().contains(QStringLiteral("Qt入门")));

    panel.setBacklinks(QString(), p3::LinkGraph{});
    QVERIFY(current->text().contains(QStringLiteral("未选择")));
    QVERIFY(empty->text().contains(QStringLiteral("打开一篇笔记")));
}

void TestBSprint2::graphDrawsAllNodesIncludingIsolatedAndFixedCircle()
{
    p3::LinkGraph graph = fixtureGraph();
    graph.nodes.append({QStringLiteral("孤立笔记"), QStringLiteral("孤立笔记")});
    GraphView view;
    view.resize(720, 540);
    view.show();
    QTest::qWait(30);
    view.setGraph(graph);

    QCOMPARE(view.displayedNodeCount(), 4);
    QCOMPARE(view.displayedEdgeCount(), 3);
    QCOMPARE(view.displayedMissingCount(), 1);
    const QList<QString> ids = {
        QStringLiteral("Qt入门"), QStringLiteral("事件循环"),
        QStringLiteral("信号槽"), QStringLiteral("孤立笔记")
    };
    QList<QPointF> positions;
    for (const QString &id : ids) {
        const QPointF p = view.nodePosition(id);
        QVERIFY(!p.isNull());
        QVERIFY(!positions.contains(p));
        positions.append(p);
    }
    // 固定圆形布局：四个节点到同一圆心的距离相等（顺序保持输入顺序）。
    const QPointF center(330.0, 250.0);
    for (const QPointF &p : positions) {
        const qreal radius = std::hypot(p.x() - center.x(), p.y() - center.y());
        QVERIFY(qAbs(radius - 150.0) < 0.01);
    }

    // 同一图重复设置：重建而不是追加。
    view.setGraph(graph);
    QCOMPARE(view.displayedNodeCount(), 4);
    QCOMPARE(view.displayedEdgeCount(), 3);
    // 空图不崩溃。
    view.setGraph(p3::LinkGraph{});
    QCOMPARE(view.displayedNodeCount(), 0);
    QCOMPARE(view.displayedEdgeCount(), 0);
    QVERIFY(view.nodePosition(QStringLiteral("Qt入门")).isNull());

    // 自引用保留一个节点、一条自环边，固定圆形位置仍可查询。
    p3::LinkGraph selfLoop;
    selfLoop.nodes = {{QStringLiteral("自环笔记"), QStringLiteral("自环笔记")}};
    selfLoop.edges = {{QStringLiteral("自环笔记"), QStringLiteral("自环笔记")}};
    view.setGraph(selfLoop);
    QCOMPARE(view.displayedNodeCount(), 1);
    QCOMPARE(view.displayedEdgeCount(), 1);
    QVERIFY(!view.nodePosition(QStringLiteral("自环笔记")).isNull());
}

void TestBSprint2::graphNodeClickEmitsRealId()
{
    GraphView view;
    view.resize(720, 540);
    view.show();
    QTest::qWait(30);
    view.setGraph(fixtureGraph());
    QTest::qWait(20);

    QSignalSpy opened(&view, &GraphView::openRequested);
    const QPoint nodePoint = view.mapFromScene(view.nodePosition(QStringLiteral("信号槽")));
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, nodePoint);
    QCOMPARE(opened.count(), 1);
    QCOMPARE(opened.takeFirst().at(0).toString(), QStringLiteral("信号槽"));

    const QPoint notePoint = view.mapFromScene(view.nodePosition(QStringLiteral("事件循环")));
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, notePoint);
    QCOMPARE(opened.count(), 1);
    QCOMPARE(opened.takeFirst().at(0).toString(), QStringLiteral("事件循环"));

}

QTEST_MAIN(TestBSprint2)
#include "tst_b_sprint2.moc"
