#include "MarkdownLinkExtractor.h"
#include "NoteGraphBuilder.h"

#include <QTest>

using namespace p3;

class TestRewriteLinks : public QObject {
    Q_OBJECT

private slots:
    void duplicateReferencesAndWhitespace()
    {
        const QString source = QStringLiteral(
            "# Qt 入门\r\n[[qt 入门]][[\tQT 入门　]]\r\n[[Qt 入门]] and [[Qt 入门二]]\n");
        const QString expected = QStringLiteral(
            "# Qt 入门\r\n[[__新标题__]][[\t__新标题__　]]\r\n[[__新标题__]] and [[Qt 入门二]]\n");
        QCOMPARE(MarkdownLinkExtractor::rewriteLinks(source, "Qt 入门", "__新标题__"), expected);
        QCOMPARE(MarkdownLinkExtractor::rewriteLinks("[[qt]] [[QT]]", "Qt", "qT"),
                 QStringLiteral("[[qT]] [[qT]]"));
    }

    void preservesOtherContent()
    {
        const auto text = QStringLiteral(
            "附件，附件说明 [附件](attachments/0123456789abcdef0123456789abcdef.png)\n"
            "[[其他附件]] [附件] [] [[ ]] [[附件\n]] [[\r附件]] [[附]件]] [[附件");
        QCOMPARE(MarkdownLinkExtractor::rewriteLinks(text, "附件", "资料"), text);
        QCOMPARE(MarkdownLinkExtractor::rewriteLinks(text, "attachments", "new"), text);
    }

    void innermostOpenerMatchesGraphRules()
    {
        const QString text = QStringLiteral("[[旧名未闭合 [[旧名]] 和 [[旧名[测试]] [[旧名");
        QCOMPARE(MarkdownLinkExtractor{}.extractLinks(text), QStringList{"旧名"});
        const auto changed = MarkdownLinkExtractor::rewriteLinks(text, "旧名", "新名");
        QCOMPARE(changed, QStringLiteral("[[旧名未闭合 [[新名]] 和 [[旧名[测试]] [[旧名"));
        QCOMPARE(MarkdownLinkExtractor{}.extractLinks(changed), QStringList{"新名"});
    }

    void unrepresentableDestination()
    {
        const QString original = QStringLiteral("[[旧名]]");
        for (const auto& target : QStringList{"", "  ", " 标题", "标题\t", "A[B", "A]B", "A\rB", "A\nB"}) {
            QVERIFY(!MarkdownLinkExtractor::canLinkTo(target));
            QCOMPARE(MarkdownLinkExtractor::rewriteLinks(original, "旧名", target), original);
        }
        QVERIFY(MarkdownLinkExtractor::canLinkTo("项目 - 进度 (2026)"));
        QCOMPARE(MarkdownLinkExtractor::rewriteLinks(original, "旧名", "旧名"), original);
    }

    void renameAndRebuildPreservesSelfAndIncomingEdges()
    {
        QList<Note> notes{
            {"Qt", "Qt", "正文 Qt [[Qt]] [[qt]] [[其他]]"},
            {"其他", "其他", "[[ QT ]] [[Qt]] [[未创建]]"}
        };
        const QString target = QStringLiteral("Qt 基础");
        for (auto& note : notes) {
            note.markdown = MarkdownLinkExtractor::rewriteLinks(note.markdown, "Qt", target);
        }
        notes[0].id = notes[0].title = target;
        const auto graph = NoteGraphBuilder{}.build(notes);
        QCOMPARE(notes[0].markdown, QStringLiteral("正文 Qt [[Qt 基础]] [[Qt 基础]] [[其他]]"));
        QCOMPARE(notes[1].markdown, QStringLiteral("[[ Qt 基础 ]] [[Qt 基础]] [[未创建]]"));
        QCOMPARE(graph.edges.size(), 3);
        QCOMPARE(graph.edges.at(0).sourceId, target);
        QCOMPARE(graph.edges.at(0).targetId, target);
        QCOMPARE(graph.edges.at(1).sourceId, target);
        QCOMPARE(graph.edges.at(1).targetId, QStringLiteral("其他"));
        QCOMPARE(graph.edges.at(2).sourceId, QStringLiteral("其他"));
        QCOMPARE(graph.edges.at(2).targetId, target);
        QCOMPARE(graph.missing.size(), 1);
        QCOMPARE(graph.missing.first().targetTitle, QStringLiteral("未创建"));
    }
};

QTEST_APPLESS_MAIN(TestRewriteLinks)
#include "test_rewrite_links.moc"
