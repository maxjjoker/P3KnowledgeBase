#include <p3/Sprint3.h>
#include <QTemporaryDir>
#include <QtTest>

namespace {
class FixedLayout final : public p3::GraphLayout {
public:
    p3::NodePositions layout(const p3::LinkGraph& graph) const override
    {
        const p3::NodePositions fixture{{"Qt入门", {0, 0}}, {"信号槽", {110, 180}},
                                         {"事件循环", {220, 0}}, {"资料卡", {-180, 80}}};
        p3::NodePositions result;
        for (const auto& n : graph.nodes)
            if (fixture.contains(n.id)) result.insert(n.id, fixture.value(n.id));
        return result;
    }
};

class TemporaryMapping final : public p3::AttachmentStore {
public:
    p3::StorageResult<QString> importFile(const QString& source) override
    {
        original = source;
        return {key, {}};
    }

    p3::StorageResult<QString> resolve(const QString& reference) const override
    {
        if (reference == key && !original.isEmpty()) return {original, {}};
        return {{}, {p3::StorageError::NotFound, QStringLiteral("未导入")}};
    }

    QString key = QStringLiteral("attachments/0123456789abcdef0123456789abcdef.png");
    QString original;
};
}

class ServiceTests final : public QObject {
    Q_OBJECT
private slots:
    void coordinatesById()
    {
        FixedLayout mock;
        const p3::GraphLayout& service = mock;
        const p3::LinkGraph graph{{{"资料卡", "资料卡"}, {"事件循环", "事件循环"},
                                    {"Qt入门", "Qt入门"}, {"信号槽", "信号槽"}}, {}, {}};
        const auto points = service.layout(graph);
        QCOMPARE(points.size(), 4);
        QVERIFY(points.contains("Qt入门"));
        QCOMPARE(points.value("Qt入门"), QPointF(0, 0));
        QCOMPARE(points.value("资料卡"), QPointF(-180, 80));
    }

    void relativeReferences()
    {
        TemporaryMapping mock;
        p3::AttachmentStore& service = mock;
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto source = temp.filePath("本地 文件.png");
        QCOMPARE(service.resolve(mock.key).status.code, p3::StorageError::NotFound);
        const auto ref = service.importFile(source);
        QVERIFY(ref.ok() && p3::isAttachmentPath(ref.value));
        QCOMPARE(service.resolve(ref.value).value, source);
        QCOMPARE(service.resolve("missing").status.code, p3::StorageError::NotFound);
    }
};

QTEST_GUILESS_MAIN(ServiceTests)
#include "ServiceTests.moc"
