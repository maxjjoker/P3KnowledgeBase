#include "MarkdownLinkExtractor.h"

#include <QTest>

using namespace p3;

namespace {

QString joinList(const QStringList& list)
{
    return list.isEmpty() ? QStringLiteral("<空>") : list.join(QStringLiteral(" / "));
}

} // namespace

// S1-03 模块内验收：按 SPEC.md「首轮联调与验收 · C 模块」与接口契约验证 extractLinks
class TestMarkdownLinkExtractor : public QObject
{
    Q_OBJECT

private slots:
    void specSample();
    void emptyAndWhitespaceInput();
    void dedupCaseFoldedKeepsFirstSpelling();
    void invalidTitlesSkipped();
    void lineBreaksAtTitleEdgesAreRejected();
    void malformedOuterOpenerRecoversInnerLink();
    void plainMarkdownWithoutLinks();
};

void TestMarkdownLinkExtractor::specSample()
{
    const MarkdownLinkExtractor extractor;
    const QString input = QStringLiteral("[[信号槽]] [[ 事件循环 ]] [[信号槽]] [[]] [[未闭合");
    const QStringList actual = extractor.extractLinks(input);
    qInfo().noquote() << "输入:" << input;
    qInfo().noquote() << "输出:" << joinList(actual);
    QCOMPARE(actual, QStringList({QStringLiteral("信号槽"), QStringLiteral("事件循环")}));
}

void TestMarkdownLinkExtractor::emptyAndWhitespaceInput()
{
    const MarkdownLinkExtractor extractor;
    QVERIFY(extractor.extractLinks(QString()).isEmpty());
    QVERIFY(extractor.extractLinks(QStringLiteral("   \n\t  ")).isEmpty());
    qInfo().noquote() << "空正文与纯空白正文: 输出均为 <空>";
}

void TestMarkdownLinkExtractor::dedupCaseFoldedKeepsFirstSpelling()
{
    const MarkdownLinkExtractor extractor;
    const QString input = QStringLiteral("[[Qt]] [[qt]] [[ QT ]] [[信号槽]] [[Qt]]");
    const QStringList actual = extractor.extractLinks(input);
    qInfo().noquote() << "输入:" << input;
    qInfo().noquote() << "输出:" << joinList(actual);
    QCOMPARE(actual, QStringList({QStringLiteral("Qt"), QStringLiteral("信号槽")}));
}

void TestMarkdownLinkExtractor::invalidTitlesSkipped()
{
    const MarkdownLinkExtractor extractor;
    const QString input = QStringLiteral("[[]] [[   ]] [[含[括号]] [[含]括号]] [[含\n换行]] [[正常]]");
    const QStringList actual = extractor.extractLinks(input);
    qInfo().noquote() << "输出:" << joinList(actual);
    // 空标题、含方括号或换行的标题均按 SPEC.md 跳过
    QCOMPARE(actual, QStringList({QStringLiteral("正常")}));
}

void TestMarkdownLinkExtractor::lineBreaksAtTitleEdgesAreRejected()
{
    const MarkdownLinkExtractor extractor;
    const QString input = QStringLiteral("[[\n前置换行]] [[末尾换行\r\n]] [[\t 正常　]]");
    QCOMPARE(extractor.extractLinks(input), QStringList({QStringLiteral("正常")}));
}

void TestMarkdownLinkExtractor::malformedOuterOpenerRecoversInnerLink()
{
    const MarkdownLinkExtractor extractor;
    const QString input = QStringLiteral("[[未闭合 [[正常]]");
    const QStringList actual = extractor.extractLinks(input);
    qInfo().noquote() << "输入:" << input;
    qInfo().noquote() << "输出:" << joinList(actual);
    QCOMPARE(actual, QStringList({QStringLiteral("正常")}));
}

void TestMarkdownLinkExtractor::plainMarkdownWithoutLinks()
{
    const MarkdownLinkExtractor extractor;
    const QString input = QStringLiteral("# Qt 信号槽\n\n- 信号与槽的连接\n- 单方括号 [不是双链]");
    QVERIFY(extractor.extractLinks(input).isEmpty());
    qInfo().noquote() << "无 [[双链]] 的普通 Markdown: 输出 <空>";
}

QTEST_MAIN(TestMarkdownLinkExtractor)
#include "test_markdown_link_extractor.moc"
