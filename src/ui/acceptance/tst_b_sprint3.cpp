#include "GraphView.h"
#include "SearchPanel.h"
#include "noteditorpanel.h"

#include <QGraphicsScene>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTextBlock>
#include <QTextBrowser>
#include <QtTest>

namespace {
const QString intro = QStringLiteral("Qt入门");
const QString loop = QStringLiteral("事件循环");
const QString signalNote = QStringLiteral("信号槽");
const QString card = QStringLiteral("资料卡");
const QString attachment = QStringLiteral("attachments/0123456789abcdef0123456789abcdef.png");
const QString markdownLink = QStringLiteral("[附件](%1)").arg(attachment);

p3::LinkGraph sample()
{
    return {{{card, card}, {loop, loop}, {intro, intro}, {signalNote, signalNote}},
            {{intro, loop}, {intro, signalNote}, {signalNote, loop}},
            {{intro, QStringLiteral("待补笔记")}}};
}

p3::NodePositions positions()
{
    return {{intro, {0, 0}}, {loop, {220, 0}}, {signalNote, {110, 180}}, {card, {-180, 80}}};
}

void capture(QWidget &widget, const QString &fileName)
{
    const QString out = qEnvironmentVariable("P3_B_CAPTURE_DIR");
    if (!out.isEmpty()) {
        QVERIFY(widget.grab().save(QDir(out).filePath(fileName)));
    }
}

void clickAnchor(QTextBrowser *preview, const QString &text)
{
    auto cursor = preview->document()->find(text);
    QVERIFY(!cursor.isNull());
    cursor.setPosition(cursor.selectionStart() + 1);
    const auto point = preview->cursorRect(cursor).center();
    QVERIFY(!preview->anchorAt(point).isEmpty());
    QTest::mouseClick(preview->viewport(), Qt::LeftButton, Qt::NoModifier, point);
}
}

class TestBSprint3 : public QObject
{
    Q_OBJECT

private slots:
    void wikiLinksPreserveMarkdownPunctuationAndIgnoreSpoofs()
    {
        NoteEditorPanel panel;
        panel.resize(1120, 730);
        panel.show();
        auto *preview = panel.findChild<QTextBrowser *>(QStringLiteral("markdownPreview"));
        QVERIFY(preview);
        const QStringList titles{QStringLiteral("__课程__"), QStringLiteral("课程"),
                                 QStringLiteral("a  b &amp; c"), QStringLiteral("`代码`"),
                                 QStringLiteral("~~删除~~"), QStringLiteral("<标题>"),
                                 QStringLiteral("P3WIKI0")};
        QString source = QStringLiteral("# 目录\n\n- **重点**\n\n"
                                        "P3WIKI0 [伪造](p3link://note/0)\n\n");
        for (const auto &title : titles) {
            source += QStringLiteral("[[") + title + QStringLiteral("]]\n\n");
        }
        source += QStringLiteral("[[   ]] [[残缺\n换行]] [[无效[内容]]");
        panel.setMarkdown(source);
        panel.refreshPreview();
        QCoreApplication::processEvents();
        QCOMPARE(panel.markdown(), source);
        QCOMPARE(preview->document()->firstBlock().blockFormat().headingLevel(), 1);
        const auto bold = preview->document()->find(QStringLiteral("重点"));
        QVERIFY(bold.block().textList());
        QVERIFY(bold.charFormat().fontWeight() >= QFont::Bold);
        QSignalSpy activated(&panel, &NoteEditorPanel::linkActivated);
        for (const auto &title : titles) {
            const QString text = QStringLiteral("[[") + title + QStringLiteral("]]");
            QVERIFY2(preview->toPlainText().contains(text), qPrintable(text));
            clickAnchor(preview, text);
            QCOMPARE(activated.count(), 1);
            QCOMPARE(activated.takeFirst().first().toString(), title);
        }
        QVERIFY(!preview->document()->find(QStringLiteral("P3WIKI0")).charFormat().isAnchor());
        clickAnchor(preview, QStringLiteral("伪造"));
        QCOMPARE(activated.count(), 0);
        QVERIFY(!preview->document()->find(QStringLiteral("残缺")).charFormat().isAnchor());
    }

    void changingActiveQueryInvalidatesPreviousSearchOnce()
    {
        SearchPanel panel;
        auto *input = panel.findChild<QLineEdit *>(QStringLiteral("searchInput"));
        auto *items = panel.findChild<QListWidget *>(QStringLiteral("searchResults"));
        QVERIFY(input && items);
        QSignalSpy queries(&panel, &SearchPanel::searchRequested);
        input->setText(QStringLiteral("队列"));
        QCOMPARE(queries.count(), 0);
        QTest::keyClick(input, Qt::Key_Return);
        QCOMPARE(queries.count(), 1);
        QCOMPARE(queries.takeFirst().first().toString(), QStringLiteral("队列"));
        panel.setResults({{intro, intro, QStringLiteral("处理队列")}});
        input->setText(QStringLiteral("队列 "));
        QCOMPARE(queries.count(), 0);
        QCOMPARE(items->count(), 1);
        input->setText(QStringLiteral("事件"));
        QCOMPARE(items->count(), 0);
        QVERIFY(items->isHidden());
        QCOMPARE(queries.count(), 1);
        QCOMPARE(queries.takeFirst().first().toString(), QString());
        input->setText(loop);
        QCOMPARE(queries.count(), 0);
        QTest::keyClick(input, Qt::Key_Return);
        QCOMPARE(queries.count(), 1);
        QCOMPARE(queries.takeFirst().first().toString(), loop);
        panel.showError(QStringLiteral("暂时不可用"));
        input->setText(card);
        QCOMPARE(queries.count(), 1);
        QCOMPARE(queries.takeFirst().first().toString(), QString());
        QCOMPARE(panel.findChild<QLabel *>(QStringLiteral("searchFeedbackLabel"))->property("state").toString(),
                 QStringLiteral("idle"));
    }

    void usesRealIdsAndExternalPositions()
    {
        GraphView view;
        view.resize(850, 520);
        const auto expected = positions();
        view.setLayoutGraph(sample(), expected);
        view.show();
        QCoreApplication::processEvents();
        QCOMPARE(view.displayedNodeCount(), 4);
        QCOMPARE(view.displayedEdgeCount(), 3);
        QCOMPARE(view.displayedMissingCount(), 1);
        QVERIFY(view.sceneRect().contains(view.scene()->itemsBoundingRect()));
        capture(view, QStringLiteral("graph.png"));
        view.resize(410, 320);
        QCoreApplication::processEvents();
        QSignalSpy opened(&view, &GraphView::openRequested);
        for (auto it = expected.cbegin(); it != expected.cend(); ++it) {
            QCOMPARE(view.nodePosition(it.key()), it.value());
            const QPoint point = view.mapFromScene(it.value());
            QVERIFY(view.viewport()->rect().contains(point));
            QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, point);
            QCOMPARE(opened.count(), 1);
            QCOMPARE(opened.takeFirst().first().toString(), it.key());
        }
    }

    void replacesAllItemsAndResizesToSelfLoop()
    {
        GraphView view;
        view.setLayoutGraph(sample(), positions());
        p3::LinkGraph single{{{loop, loop}}, {{loop, loop}}, {}};
        view.setLayoutGraph(single, {{loop, {-840, -980}}});
        QCOMPARE(view.displayedNodeCount(), 1);
        QCOMPARE(view.displayedEdgeCount(), 1);
        QCOMPARE(view.displayedMissingCount(), 0);
        QVERIFY(view.sceneRect().contains(view.scene()->itemsBoundingRect()));
        QCOMPARE(view.nodePosition(card), QPointF());
        view.setLayoutGraph({}, positions());
        QCOMPARE(view.displayedNodeCount(), 0);
        QCOMPARE(view.displayedEdgeCount(), 0);
        QCOMPARE(view.nodePosition(loop), QPointF());
    }

    void toolbarZoomAndResetPreservePositions()
    {
        GraphView view;
        view.resize(850, 520);
        view.setLayoutGraph(sample(), positions());
        view.show();
        QCoreApplication::processEvents();
        auto *in = view.findChild<QPushButton *>(QStringLiteral("graphZoomIn"));
        auto *out = view.findChild<QPushButton *>(QStringLiteral("graphZoomOut"));
        auto *fit = view.findChild<QPushButton *>(QStringLiteral("graphFit"));
        auto *summary = view.findChild<QLabel *>(QStringLiteral("graphSummary"));
        QVERIFY(in && out && fit && summary);
        QVERIFY(summary->text().contains(QStringLiteral("节点 4")));
        const auto initial = view.transform().m11();
        QTest::mouseClick(in, Qt::LeftButton);
        QVERIFY(view.transform().m11() > initial);
        QTest::mouseClick(out, Qt::LeftButton);
        QCOMPARE(view.transform().m11(), initial);
        QTest::mouseClick(out, Qt::LeftButton);
        QVERIFY(view.transform().m11() < initial);
        QTest::mouseClick(fit, Qt::LeftButton);
        QCOMPARE(view.transform().m11(), initial);
        QCOMPARE(view.nodePosition(card), QPointF(-180, 80));
    }

    void invalidCoordinateFallsBackForAllNodes()
    {
        GraphView view, reference;
        const auto graph = sample();
        reference.setGraph(graph);
        auto invalid = positions();
        invalid.remove(signalNote);
        for (int i = 0; i < 3; ++i) {
            if (i == 1) invalid[signalNote] = QPointF(qQNaN(), 90);
            if (i == 2) invalid[signalNote] = QPointF(110, qInf());
            view.setLayoutGraph(graph, invalid);
            for (const auto &node : graph.nodes)
                QCOMPARE(view.nodePosition(node.id), reference.nodePosition(node.id));
        }
    }

    void insertionIsUndoableAndWaitsForPreview()
    {
        NoteEditorPanel panel;
        panel.show();
        auto *editor = panel.findChild<QPlainTextEdit *>(QStringLiteral("noteEditor"));
        auto *button = panel.findChild<QPushButton *>(QStringLiteral("importAttachmentButton"));
        auto *preview = panel.findChild<QTextBrowser *>(QStringLiteral("markdownPreview"));
        QVERIFY(editor && button && preview);
        const QString source = QStringLiteral("前文后文");
        panel.setMarkdown(source);
        panel.refreshPreview();
        auto cursor = editor->textCursor();
        cursor.setPosition(2);
        editor->setTextCursor(cursor);
        QSignalSpy requests(&panel, &NoteEditorPanel::importAttachmentRequested);
        QTest::mouseClick(button, Qt::LeftButton);
        QCOMPARE(requests.count(), 1);
        QCOMPARE(panel.markdown(), source);
        panel.insertAttachment(QStringLiteral("../") + attachment);
        QCOMPARE(panel.markdown(), source);
        panel.insertAttachment(attachment);
        QCOMPARE(panel.markdown(), QStringLiteral("前文") + markdownLink + QStringLiteral("后文"));
        QVERIFY(panel.isPreviewPending());
        QCOMPARE(preview->toPlainText(), source);
        editor->undo();
        QCOMPARE(panel.markdown(), source);
        QVERIFY(!panel.isPreviewPending());
    }

    void attachmentAndWikiLinksHaveIndependentSignals()
    {
        NoteEditorPanel panel;
        panel.resize(1050, 520);
        panel.show();
        auto *preview = panel.findChild<QTextBrowser *>(QStringLiteral("markdownPreview"));
        QVERIFY(preview);
        QVERIFY(!preview->openLinks() && !preview->openExternalLinks());
        const auto source = QStringLiteral("# 资料卡\n\n图谱示例见下方链接。\n\n")
            + markdownLink + QStringLiteral("\n\n另见 [[事件循环]]。");
        panel.setMarkdown(source);
        panel.refreshPreview();
        QCoreApplication::processEvents();
        capture(panel, QStringLiteral("editor.png"));
        QVERIFY(preview->document()->find(QStringLiteral("附件")).charFormat().fontUnderline());
        QSignalSpy links(&panel, &NoteEditorPanel::linkActivated);
        QSignalSpy files(&panel, &NoteEditorPanel::attachmentActivated);
        clickAnchor(preview, QStringLiteral("[[事件循环]]"));
        QCOMPARE(links.count(), 1);
        QCOMPARE(links.takeFirst().first().toString(), loop);
        QCOMPARE(files.count(), 0);
        QString afterRefresh;
        connect(&panel, &NoteEditorPanel::attachmentActivated, &panel,
                [&](const QString &path) {
                    panel.setMarkdown(QStringLiteral("新笔记"));
                    panel.refreshPreview();
                    afterRefresh = path;
                });
        clickAnchor(preview, QStringLiteral("附件"));
        QCOMPARE(files.count(), 1);
        QCOMPARE(files.takeFirst().first().toString(), attachment);
        QCOMPARE(afterRefresh, attachment);
        QCOMPARE(links.count(), 0);
        QCOMPARE(preview->toPlainText(), QStringLiteral("新笔记"));
    }

    void blocksExternalAndInvalidLinks()
    {
        NoteEditorPanel panel;
        panel.resize(1050, 520);
        panel.show();
        auto *preview = panel.findChild<QTextBrowser *>(QStringLiteral("markdownPreview"));
        QVERIFY(preview);
        QSignalSpy files(&panel, &NoteEditorPanel::attachmentActivated);
        QSignalSpy links(&panel, &NoteEditorPanel::linkActivated);
        QSignalSpy clicks(preview, &QTextBrowser::anchorClicked);
        for (const auto &bad : {QStringLiteral("https://example.org/") + attachment,
                                QStringLiteral("file:///") + attachment,
                                QStringLiteral("../") + attachment,
                                attachment + QStringLiteral("?x=1"),
                                attachment + QStringLiteral(".exe")}) {
            panel.setMarkdown(QStringLiteral("[外链](%1)").arg(bad));
            panel.refreshPreview();
            clickAnchor(preview, QStringLiteral("外链"));
            QCOMPARE(clicks.count(), 1);
            clicks.clear();
            QCOMPARE(files.count(), 0);
            QCOMPARE(links.count(), 0);
        }
    }

    void previewSubstitutesImagesInsteadOfLoadingFiles()
    {
        NoteEditorPanel panel;
        auto *preview = panel.findChild<QTextBrowser *>(QStringLiteral("markdownPreview"));
        QVERIFY(preview);
        for (const auto &url : {QStringLiteral("file:///example.png"),
                                QStringLiteral("https://example.org/picture.png")}) {
            panel.setMarkdown(QStringLiteral("![示例](%1)").arg(url));
            panel.refreshPreview();
            const QVariant image = preview->document()->resource(QTextDocument::ImageResource, QUrl(url));
            QCOMPARE(image.value<QImage>().size(), QSize(1, 1));
        }
    }
};

QTEST_MAIN(TestBSprint3)
#include "tst_b_sprint3.moc"
