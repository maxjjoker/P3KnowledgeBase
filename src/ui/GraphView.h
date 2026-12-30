#pragma once

#include <QGraphicsView>
#include <QHash>
#include <QPointF>
#include <p3/Sprint2.h>

class QMouseEvent;
class QResizeEvent;

/*!
 * \brief P3 第二轮 S2-09：固定圆形布局的基础图谱（QGraphicsView）。
 *
 * graph.nodes 的每个 NoteSummary 都画一个节点（含孤立笔记），保持输入顺序；
 * graph.edges 画有向边与箭头；自引用画一条自环；缺页不进入有效边，只计入状态行。
 * 左键点击节点发出真实 NoteId，由 A 的 openNote(id) 统一处理未保存确认与打开。
 * 布局是固定圆形，不做力导向（留给第三轮）。
 */
class GraphView final : public QGraphicsView
{
    Q_OBJECT

public:
    explicit GraphView(QWidget *parent = nullptr);

    /*! 用 C 的 LinkGraph 重建场景；会清掉上一份图。 */
    void setGraph(const p3::LinkGraph &graph);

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

private:
    void fitGraph();

    QGraphicsScene *m_scene = nullptr;
    QHash<QString, QPointF> m_positions;
    int m_nodeCount = 0;
    int m_edgeCount = 0;
    int m_missingCount = 0;
    bool m_hasGraph = false;
};
