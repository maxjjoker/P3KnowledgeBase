#include "NoteGraphBuilder.h"

#include <QDir>
#include <QFile>
#include <QTest>

using namespace p3;

namespace {

QStringList nodeIds(const LinkGraph& graph)
{
    QStringList ids;
    for (const NoteSummary& node : graph.nodes) {
        ids.append(node.id);
    }
    return ids;
}

QStringList edgeStrings(const LinkGraph& graph)
{
    QStringList edges;
    for (const LinkEdge& edge : graph.edges) {
        edges.append(edge.sourceId + QStringLiteral("->") + edge.targetId);
    }
    return edges;
}

QStringList missingStrings(const LinkGraph& graph)
{
    QStringList missing;
    for (const MissingLink& link : graph.missing) {
        missing.append(link.sourceId + QStringLiteral(" -> ") + link.targetTitle);
    }
    return missing;
}

// 按 SPEC.md：反向链接通过筛选 targetId 等于当前 ID 的边得到（每篇来源只出现一次）
QStringList backlinksOf(const LinkGraph& graph, const NoteId& id)
{
    QStringList sources;
    for (const LinkEdge& edge : graph.edges) {
        if (edge.targetId == id && !sources.contains(edge.sourceId)) {
            sources.append(edge.sourceId);
        }
    }
    return sources;
}

QString show(const QStringList& list)
{
    return list.isEmpty() ? QStringLiteral("<空>") : list.join(QStringLiteral(" | "));
}

Note loadFixtureNote(const QString& id)
{
    QFile file(QDir(QStringLiteral(P3_SPRINT2_FIXTURE_DIR)).filePath(id + QStringLiteral(".md")));
    if (!file.open(QIODevice::ReadOnly)) {
        return Note{id, id, QString()};
    }
    return Note{id, id, QString::fromUtf8(file.readAll())};
}

QList<Note> threeFixtureNotes()
{
    return {loadFixtureNote(QStringLiteral("Qt入门")),
            loadFixtureNote(QStringLiteral("事件循环")),
            loadFixtureNote(QStringLiteral("信号槽"))};
}

} // namespace

// S2-03 模块内验收：按 SPEC.md 第二轮「C 关系图」与 tests/fixtures/sprint2 验证 NoteGraphBuilder
class TestNoteGraphBuilder : public QObject
{
    Q_OBJECT

private slots:
    void sprint2Fixtures();
    void emptyLibrary();
    void isolatedNote();
    void mutualAndSelfReferences();
    void caseFoldedMatchingAndDuplicateTargets();
    void rebuildAfterRemovingLinks();
};

void TestNoteGraphBuilder::sprint2Fixtures()
{
    const NoteGraphBuilder builder;
    const LinkGraph graph = builder.build(threeFixtureNotes());

    qInfo().noquote() << "节点:" << show(nodeIds(graph));
    qInfo().noquote() << "边:" << show(edgeStrings(graph));
    qInfo().noquote() << "缺页:" << show(missingStrings(graph));
    qInfo().noquote() << "《事件循环》反链:" << show(backlinksOf(graph, QStringLiteral("事件循环")));

    QCOMPARE(nodeIds(graph), QStringList({QStringLiteral("Qt入门"), QStringLiteral("事件循环"), QStringLiteral("信号槽")}));
    QCOMPARE(edgeStrings(graph),
             QStringList({QStringLiteral("Qt入门->事件循环"),
                          QStringLiteral("Qt入门->信号槽"),
                          QStringLiteral("信号槽->事件循环")}));
    QCOMPARE(missingStrings(graph), QStringList({QStringLiteral("Qt入门 -> 待补笔记")}));
    QCOMPARE(backlinksOf(graph, QStringLiteral("事件循环")),
             QStringList({QStringLiteral("Qt入门"), QStringLiteral("信号槽")}));
    QCOMPARE(backlinksOf(graph, QStringLiteral("信号槽")), QStringList({QStringLiteral("Qt入门")}));
    QVERIFY(backlinksOf(graph, QStringLiteral("Qt入门")).isEmpty());
}

void TestNoteGraphBuilder::emptyLibrary()
{
    const NoteGraphBuilder builder;
    const LinkGraph graph = builder.build({});
    qInfo().noquote() << "空库: 节点" << show(nodeIds(graph)) << "边" << show(edgeStrings(graph))
                      << "缺页" << show(missingStrings(graph));
    QVERIFY(graph.nodes.isEmpty());
    QVERIFY(graph.edges.isEmpty());
    QVERIFY(graph.missing.isEmpty());
}

void TestNoteGraphBuilder::isolatedNote()
{
    const NoteGraphBuilder builder;
    const QList<Note> notes = {Note{QStringLiteral("孤立"), QStringLiteral("孤立"),
                                    QStringLiteral("# 孤立\n\n没有引用任何笔记。")}};
    const LinkGraph graph = builder.build(notes);
    qInfo().noquote() << "孤立笔记: 节点" << show(nodeIds(graph)) << "边" << show(edgeStrings(graph));
    QCOMPARE(nodeIds(graph), QStringList({QStringLiteral("孤立")}));
    QVERIFY(graph.edges.isEmpty());
    QVERIFY(graph.missing.isEmpty());
}

void TestNoteGraphBuilder::mutualAndSelfReferences()
{
    const NoteGraphBuilder builder;
    const QList<Note> notes = {
        Note{QStringLiteral("A"), QStringLiteral("A"), QStringLiteral("[[B]] 与 [[A]] 和 [[B]]")},
        Note{QStringLiteral("B"), QStringLiteral("B"), QStringLiteral("[[A]]")},
        Note{QStringLiteral("C"), QStringLiteral("C"), QStringLiteral("孤立")},
    };
    const LinkGraph graph = builder.build(notes);
    qInfo().noquote() << "互相引用与自引用: 边" << show(edgeStrings(graph));
    QCOMPARE(nodeIds(graph), QStringList({QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C")}));
    QCOMPARE(edgeStrings(graph),
             QStringList({QStringLiteral("A->B"), QStringLiteral("A->A"), QStringLiteral("B->A")}));
    QVERIFY(graph.missing.isEmpty());
}

void TestNoteGraphBuilder::caseFoldedMatchingAndDuplicateTargets()
{
    const NoteGraphBuilder builder;
    const QList<Note> notes = {
        Note{QStringLiteral("Qt入门"), QStringLiteral("Qt入门"), QStringLiteral("[[事件循环]]")},
        Note{QStringLiteral("事件循环"), QStringLiteral("事件循环"),
             QStringLiteral("[[qt入门]] [[QT入门]] [[缺页X]] [[缺页x]]")},
    };
    const LinkGraph graph = builder.build(notes);
    qInfo().noquote() << "大小写不同: 边" << show(edgeStrings(graph)) << "缺页" << show(missingStrings(graph));
    QCOMPARE(edgeStrings(graph),
             QStringList({QStringLiteral("Qt入门->事件循环"), QStringLiteral("事件循环->Qt入门")}));
    QCOMPARE(missingStrings(graph), QStringList({QStringLiteral("事件循环 -> 缺页X")}));
}

void TestNoteGraphBuilder::rebuildAfterRemovingLinks()
{
    const NoteGraphBuilder builder;
    QList<Note> notes = threeFixtureNotes();

    // 类似全组验收第 4 步：删掉《Qt入门》中两处 [[事件循环]] 后重建
    Note& qt = notes[0];
    qt.markdown.remove(QStringLiteral("[[事件循环]]"));
    const LinkGraph afterRemovingLoopLinks = builder.build(notes);
    qInfo().noquote() << "移除 [[事件循环]] 后: 边" << show(edgeStrings(afterRemovingLoopLinks))
                      << "缺页" << show(missingStrings(afterRemovingLoopLinks))
                      << "《事件循环》反链" << show(backlinksOf(afterRemovingLoopLinks, QStringLiteral("事件循环")));
    QCOMPARE(nodeIds(afterRemovingLoopLinks),
             QStringList({QStringLiteral("Qt入门"), QStringLiteral("事件循环"), QStringLiteral("信号槽")}));
    QCOMPARE(edgeStrings(afterRemovingLoopLinks),
             QStringList({QStringLiteral("Qt入门->信号槽"), QStringLiteral("信号槽->事件循环")}));
    QCOMPARE(missingStrings(afterRemovingLoopLinks), QStringList({QStringLiteral("Qt入门 -> 待补笔记")}));
    QCOMPARE(backlinksOf(afterRemovingLoopLinks, QStringLiteral("事件循环")),
             QStringList({QStringLiteral("信号槽")}));

    // 再移除《Qt入门》全部链接后重建
    qt.markdown.remove(QStringLiteral("[[信号槽]]"));
    qt.markdown.remove(QStringLiteral("[[待补笔记]]"));
    const LinkGraph afterRemovingAllLinks = builder.build(notes);
    qInfo().noquote() << "移除《Qt入门》全部链接后: 边" << show(edgeStrings(afterRemovingAllLinks))
                      << "缺页" << show(missingStrings(afterRemovingAllLinks));
    QCOMPARE(nodeIds(afterRemovingAllLinks),
             QStringList({QStringLiteral("Qt入门"), QStringLiteral("事件循环"), QStringLiteral("信号槽")}));
    QCOMPARE(edgeStrings(afterRemovingAllLinks), QStringList({QStringLiteral("信号槽->事件循环")}));
    QVERIFY(afterRemovingAllLinks.missing.isEmpty());
}

QTEST_MAIN(TestNoteGraphBuilder)
#include "test_note_graph_builder.moc"
