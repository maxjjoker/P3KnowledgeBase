#include "GraphView.h"

#include <QBrush>
#include <QFont>
#include <QFontMetrics>
#include <QGraphicsEllipseItem>
#include <QGraphicsLineItem>
#include <QGraphicsPathItem>
#include <QGraphicsPolygonItem>
#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPolygonF>
#include <QResizeEvent>
#include <QVector2D>

#include <cmath>

namespace {

constexpr qreal kPi = 3.14159265358979323846;
constexpr qreal kNodeRadius = 43.0;
constexpr qreal kCircleRadius = 150.0;
constexpr QPointF kCenter(330.0, 250.0);
const QColor kEdgeColor(0x64, 0x74, 0x8B);
const QColor kNodeFill(0xDB, 0xEA, 0xFE);
const QColor kNodeBorder(0x25, 0x63, 0xEB);
const QColor kNodeText(0x10, 0x23, 0x3F);

QGraphicsPolygonItem *addArrow(QGraphicsScene *scene, const QPointF &tip,
                               const QPointF &direction)
{
    const qreal length = std::hypot(direction.x(), direction.y());
    if (length < 0.001) {
        return nullptr;
    }
    const QPointF unit(direction.x() / length, direction.y() / length);
    const QPointF normal(-unit.y(), unit.x());
    const QPointF base = tip - unit * 12.0;
    QPolygonF triangle;
    triangle << tip << base + normal * 5.5 << base - normal * 5.5;
    QGraphicsPolygonItem *arrow = scene->addPolygon(
        triangle, QPen(Qt::NoPen), QBrush(kEdgeColor));
    arrow->setZValue(1);
    return arrow;
}

} // namespace

GraphView::GraphView(QWidget *parent)
    : QGraphicsView(parent)
    , m_scene(new QGraphicsScene(this))
{
    setObjectName(QStringLiteral("noteGraphView"));
    setAccessibleName(QStringLiteral("笔记关系图谱"));
    setScene(m_scene);
    setRenderHint(QPainter::Antialiasing, true);
    setRenderHint(QPainter::TextAntialiasing, true);
    setFrameShape(QFrame::NoFrame);
    setBackgroundBrush(QColor(0xFC, 0xFD, 0xFF));
    setDragMode(QGraphicsView::NoDrag);
    setTransformationAnchor(QGraphicsView::AnchorViewCenter);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setMinimumSize(360, 300);
    m_scene->setSceneRect(0.0, 0.0, 660.0, 500.0);
}

void GraphView::setGraph(const p3::LinkGraph &graph)
{
    m_scene->clear();
    m_positions.clear();
    m_nodeCount = graph.nodes.size();
    m_edgeCount = 0;
    m_missingCount = graph.missing.size();
    m_hasGraph = true;

    const int count = graph.nodes.size();
    for (int i = 0; i < count; ++i) {
        QPointF position = kCenter;
        if (count > 1) {
            const qreal angle = -kPi / 2.0 + (2.0 * kPi * i) / count;
            position += QPointF(std::cos(angle) * kCircleRadius,
                                std::sin(angle) * kCircleRadius);
        }
        m_positions.insert(graph.nodes.at(i).id, position);
    }

    // 先画有效边（底层），再画节点（上层），箭头在目标节点边界处。
    for (const p3::LinkEdge &edge : graph.edges) {
        if (!m_positions.contains(edge.sourceId) || !m_positions.contains(edge.targetId)) {
            continue;
        }
        const QPointF source = m_positions.value(edge.sourceId);
        const QPointF target = m_positions.value(edge.targetId);
        if (edge.sourceId == edge.targetId) {
            const QPointF start = source + QPointF(-0.45 * kNodeRadius, -0.89 * kNodeRadius);
            const QPointF tip = source + QPointF(0.45 * kNodeRadius, -0.89 * kNodeRadius);
            const QPointF c1 = source + QPointF(-1.6 * kNodeRadius, -1.95 * kNodeRadius);
            const QPointF c2 = source + QPointF(1.6 * kNodeRadius, -1.95 * kNodeRadius);
            QPainterPath path(start);
            path.cubicTo(c1, c2, tip);
            QGraphicsPathItem *loop = m_scene->addPath(
                path, QPen(kEdgeColor, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            loop->setZValue(0);
            addArrow(m_scene, tip, tip - c2);
            ++m_edgeCount;
            continue;
        }

        const QVector2D delta(target - source);
        const qreal length = delta.length();
        if (length < 0.001) {
            continue;
        }
        const QVector2D unit = delta / length;
        const QPointF direction(unit.x(), unit.y());
        const QPointF start = source + direction * (kNodeRadius + 2.0);
        const QPointF tip = target - direction * kNodeRadius;
        QGraphicsLineItem *line = m_scene->addLine(
            QLineF(start, tip),
            QPen(kEdgeColor, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        line->setZValue(0);
        addArrow(m_scene, tip, direction);
        ++m_edgeCount;
    }

    QFont nodeFont(QStringLiteral("Microsoft YaHei UI"));
    nodeFont.setPointSize(10);
    nodeFont.setBold(true);
    const QFontMetrics metrics(nodeFont);
    for (const p3::NoteSummary &summary : graph.nodes) {
        const QPointF position = m_positions.value(summary.id);
        auto *node = new QGraphicsEllipseItem(
            -kNodeRadius, -kNodeRadius, 2.0 * kNodeRadius, 2.0 * kNodeRadius);
        node->setPos(position);
        node->setBrush(QBrush(kNodeFill));
        node->setPen(QPen(kNodeBorder, 2.5));
        node->setZValue(2);
        node->setData(0, summary.id);
        node->setToolTip(QStringLiteral("点击打开《%1》").arg(summary.id));
        m_scene->addItem(node);

        const QString display = summary.title.trimmed().isEmpty() ? summary.id : summary.title;
        const QString elided = metrics.elidedText(
            display, Qt::ElideRight, static_cast<int>(2.0 * kNodeRadius - 12.0));
        auto *label = new QGraphicsSimpleTextItem(elided, node);
        label->setFont(nodeFont);
        label->setBrush(QBrush(kNodeText));
        label->setData(0, summary.id);
        label->setAcceptedMouseButtons(Qt::NoButton);
        const QRectF textRect = label->boundingRect();
        label->setPos(-textRect.width() / 2.0, -textRect.height() / 2.0);
        label->setZValue(3);
    }

    QFont metaFont(QStringLiteral("Microsoft YaHei UI"));
    metaFont.setPointSize(9);
    auto *meta = m_scene->addSimpleText(
        QStringLiteral("节点 %1  ·  有效边 %2  ·  缺页 %3")
            .arg(m_nodeCount)
            .arg(m_edgeCount)
            .arg(m_missingCount),
        metaFont);
    meta->setBrush(QBrush(QColor(0x52, 0x62, 0x7A)));
    meta->setPos(18.0, 14.0);
    meta->setAcceptedMouseButtons(Qt::NoButton);
    meta->setZValue(5);

    if (count == 0) {
        QFont emptyFont(QStringLiteral("Microsoft YaHei UI"));
        emptyFont.setPointSize(13);
        auto *empty = m_scene->addSimpleText(QStringLiteral("暂无可显示的笔记"), emptyFont);
        empty->setBrush(QBrush(QColor(0x6B, 0x7D, 0x94)));
        const QRectF bounds = empty->boundingRect();
        empty->setPos(kCenter.x() - bounds.width() / 2.0,
                      kCenter.y() - bounds.height() / 2.0);
        empty->setAcceptedMouseButtons(Qt::NoButton);
        empty->setZValue(5);
    }

    m_scene->setSceneRect(0.0, 0.0, 660.0, 500.0);
    fitGraph();
    viewport()->update();
}

QPointF GraphView::nodePosition(const p3::NoteId &id) const
{
    return m_positions.value(id);
}

void GraphView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        QGraphicsItem *item = itemAt(event->position().toPoint());
        while (item) {
            const p3::NoteId id = item->data(0).toString();
            if (!id.isEmpty()) {
                emit openRequested(id);
                event->accept();
                return;
            }
            item = item->parentItem();
        }
    }
    QGraphicsView::mousePressEvent(event);
}

void GraphView::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    if (m_hasGraph) {
        fitGraph();
    }
}

void GraphView::fitGraph()
{
    if (!m_scene) {
        return;
    }
    fitInView(m_scene->sceneRect(), Qt::KeepAspectRatio);
}
