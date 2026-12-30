#include "ForceDirectedLayout.h"
#include "NoteGraphBuilder.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLineF>
#include <QTest>

#include <cmath>
#include <limits>

using namespace p3;

namespace {

LinkGraph numberedGraph(int count)
{
    LinkGraph graph;
    for (int i = 0; i < count; ++i) {
        const auto id = QString::number(i);
        graph.nodes.append(NoteSummary{id, id});
    }
    return graph;
}

void checkCoordinates(const LinkGraph& graph, const NodePositions& positions)
{
    QCOMPARE(positions.size(), graph.nodes.size());
    for (const auto& node : graph.nodes) {
        QVERIFY(positions.contains(node.id));
        const auto point = positions.value(node.id);
        QVERIFY(std::isfinite(point.x()));
        QVERIFY(std::isfinite(point.y()));
    }
}

qreal distance(const NodePositions& positions, const QString& first, const QString& second)
{
    return QLineF(positions.value(first), positions.value(second)).length();
}

qreal closestPair(const NodePositions& positions)
{
    qreal minimum = std::numeric_limits<qreal>::max();
    for (auto i = positions.cbegin(); i != positions.cend(); ++i) {
        for (auto j = positions.cbegin(); j != i; ++j) {
            minimum = qMin(minimum, QLineF(i.value(), j.value()).length());
        }
    }
    return minimum;
}

} // namespace

class TestForceDirectedLayout : public QObject {
    Q_OBJECT

private slots:
    void emptySinglePair()
    {
        const ForceDirectedLayout service;
        QVERIFY(service.layout({}).isEmpty());
        QCOMPARE(service.layout(numberedGraph(1)), NodePositions({{"0", QPointF()}}));
        LinkGraph pair = numberedGraph(2);
        pair.edges = {{"0", "1"}};
        const auto positions = service.layout(pair);
        checkCoordinates(pair, positions);
        QVERIFY(distance(positions, "0", "1") >= 110.0);
    }

    void edgeChangesDistance()
    {
        const ForceDirectedLayout service;
        auto graph = numberedGraph(3);
        graph.edges = {{"0", "1"}};
        const auto first = service.layout(graph);
        graph.edges = {{"0", "2"}};
        const auto second = service.layout(graph);
        const auto before = distance(first, "0", "1");
        const auto after = distance(second, "0", "1");
        qInfo() << "distance(0,1) with edge 0->1 vs 0->2:" << before << after;
        QVERIFY(before + 5.0 < after);
        QVERIFY(distance(first, "0", "2") > distance(second, "0", "2") + 5.0);
    }

    void ignoresLoopsAndUnknownIds()
    {
        const ForceDirectedLayout service;
        auto graph = numberedGraph(3);
        graph.edges = {{"0", "1"}, {"1", "0"}};
        const auto expected = service.layout(graph);
        checkCoordinates(graph, expected);
        graph.edges.append(LinkEdge{"1", "1"});
        graph.edges.append(LinkEdge{"0", "missing"});
        graph.missing.append(MissingLink{"1", "missing"});
        QCOMPARE(service.layout(graph), expected);
        QVERIFY(closestPair(expected) >= 110.0);
    }

    void fixedLibrary()
    {
        QList<Note> notes;
        const QDir root(QStringLiteral(P3_SPRINT3_LIBRARY));
        for (const auto& id : QStringList{"Qt入门", "事件循环", "信号槽", "资料卡"}) {
            QFile file(root.filePath(id + ".md"));
            QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(file.errorString()));
            notes.append(Note{id, id, QString::fromUtf8(file.readAll())});
        }
        const NoteGraphBuilder builder;
        const auto graph = builder.build(notes);
        QCOMPARE(graph.nodes.size(), 4);
        QCOMPARE(graph.edges.size(), 3);
        QCOMPARE(graph.missing.size(), 1);
        QCOMPARE(graph.missing.first().targetTitle, QStringLiteral("待补笔记"));
        for (const auto& edge : graph.edges) {
            QVERIFY(edge.sourceId != "资料卡" && edge.targetId != "资料卡");
        }

        const ForceDirectedLayout service;
        const auto positions = service.layout(graph);
        const auto repeat = service.layout(graph);
        checkCoordinates(graph, positions);
        checkCoordinates(graph, repeat);
        for (const auto& node : graph.nodes) {
            const auto center = positions.value(node.id);
            qInfo().noquote() << node.id << center;
            const auto delta = repeat.value(node.id) - center;
            QVERIFY(std::abs(delta.x()) <= 0.01 && std::abs(delta.y()) <= 0.01);
        }
        qInfo() << "closest centers:" << closestPair(positions);
        QVERIFY(closestPair(positions) >= 110.0);

        notes[0].markdown.remove(QStringLiteral("[[事件循环]]"));
        const auto revised = builder.build(notes);
        QCOMPARE(revised.edges.size(), 2);
        const auto next = service.layout(revised);
        checkCoordinates(revised, next);
        QVERIFY(closestPair(next) >= 110.0);
        QVERIFY(next != positions);
    }

    void denseClusters()
    {
        auto graph = numberedGraph(96);
        for (int i = 0; i < graph.nodes.size(); ++i) {
            for (int j = 0; j < i; ++j) {
                graph.edges.append(LinkEdge{QString::number(i), QString::number(j)});
            }
        }
        const auto positions = ForceDirectedLayout{}.layout(graph);
        checkCoordinates(graph, positions);
        const auto minimum = closestPair(positions);
        qInfo() << "fully connected 96 nodes, closest centers:" << minimum;
        QVERIFY(minimum >= 110.0);
    }

    void manyReferences()
    {
        QList<Note> notes;
        QString markdown;
        const int count = 2048;
        for (int i = 0; i < count; ++i) {
            const QString id = "Note" + QString::number(i);
            notes.append(Note{id, id, {}});
            markdown += "[[" + id + "]] [[" + id.toUpper() + "]] ";
        }
        notes.append(Note{"index", "index", markdown});
        QElapsedTimer timer;
        timer.start();
        const auto graph = NoteGraphBuilder{}.build(notes);
        qInfo() << "2048 linked notes with repeated references, build (ms)" << timer.nsecsElapsed() / 1e6;
        QCOMPARE(graph.edges.size(), count);
        for (int i = 0; i < count; ++i) {
            QCOMPARE(graph.edges.at(i).sourceId, QStringLiteral("index"));
            QCOMPARE(graph.edges.at(i).targetId, notes.at(i).id);
        }
    }

    void scale_data()
    {
        QTest::addColumn<int>("count");
        QTest::newRow("small") << 32;
        QTest::newRow("medium") << 256;
        QTest::newRow("large") << 1024;
        QTest::newRow("stress") << 4096;
    }

    void scale()
    {
        QFETCH(int, count);
        auto graph = numberedGraph(count);
        for (int i = 1; i < count; ++i) {
            graph.edges.append(LinkEdge{QString::number((i - 1) / 3), QString::number(i)});
        }
        QElapsedTimer timer;
        timer.start();
        const auto positions = ForceDirectedLayout{}.layout(graph);
        qInfo() << "n =" << count << "elapsed (ms)" << timer.nsecsElapsed() / 1e6;
        checkCoordinates(graph, positions);
        if (count <= 1024) {
            const auto minDistance = closestPair(positions);
            qInfo() << "closest centers:" << minDistance;
            QVERIFY(minDistance >= 110.0);
        }
    }
};

QTEST_APPLESS_MAIN(TestForceDirectedLayout)
#include "test_force_directed_layout.moc"
