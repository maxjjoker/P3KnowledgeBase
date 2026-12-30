#pragma once

#include <QGraphicsView>
#include <p3/Sprint3.h>

class QLabel;
class QMouseEvent;
class QResizeEvent;
class QWheelEvent;

/*!
 * \brief 以真实 ID 对齐外部布局与笔记关系，坐标缺失时回退到圆形布局。
 *
 * graph.nodes 的每个 NoteSummary 都画一个节点（含孤立笔记），保持输入顺序；
 * graph.edges 画有向边与箭头；自引用画一条自环；缺页不进入有效边，只计入状态行。
 * 左键点击节点发出真实 NoteId，由 A 的 openNote(id) 统一处理未保存确认与打开。
 */
class GraphView final : public QGraphicsView
{
    Q_OBJECT

public:
    explicit GraphView(QWidget *parent = nullptr);

    /*! 用 C 的 LinkGraph 重建场景；会清掉上一份图。 */
    void setGraph(const p3::LinkGraph &graph);
    void setLayoutGraph(const p3::LinkGraph &graph, const p3::NodePositions &positions);

    /*! 节点在场景中的坐标；不存在时返回空 QPointF（测试/自动化辅助）。 */
    QPointF nodePosition(const p3::NoteId &id) const;

    int displayedNodeCount() const { return m_nodeCount; }
    int displayedEdgeCount() const { return m_edgeCount; }
    int displayedMissingCount() const { return m_missingCount; }

signals:
    /*! 点击节点：参数是该节点保留的真实 NoteId。 */
    void openRequested(const p3::NoteId &id);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    void drawGraph(const p3::LinkGraph &graph);
    void fitGraph();
    void zoomBy(qreal factor);

    QGraphicsScene *m_scene = nullptr;
    QWidget *m_toolbar = nullptr;
    QLabel *m_summary = nullptr;
    QLabel *m_hint = nullptr;
    p3::NodePositions m_positions;
    qreal m_zoom = 1.0;
    int m_nodeCount = 0;
    int m_edgeCount = 0;
    int m_missingCount = 0;
    bool m_hasGraph = false;
};
