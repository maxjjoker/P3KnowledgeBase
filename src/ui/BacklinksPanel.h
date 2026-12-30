#pragma once

#include <QStringList>
#include <QWidget>
#include <p3/Contracts.h>
#include <p3/Sprint2.h>

class QLabel;
class QListWidget;

/*!
 * \brief P3 第二轮 S2-07：当前笔记的反向链接面板。
 *
 * A 把当前笔记 ID 与 C 构建的同一份 LinkGraph 交给 setBacklinks()。
 * B 只筛选 targetId == currentId 的有效边并按来源去重；点击反链发出真实来源 ID，
 * 是否打开、未保存确认、缺页提示均由 A 的 openNote(id) 统一处理。
 */
class BacklinksPanel final : public QWidget
{
    Q_OBJECT

public:
    explicit BacklinksPanel(QWidget *parent = nullptr);

    /*! 用当前笔记 ID 过滤关系图并替换列表；不修改传入的关系图。 */
    void setBacklinks(const p3::NoteId &currentId, const p3::LinkGraph &graph);

    /*! 当前显示的反链来源 ID，顺序与去重后的边顺序一致（便于测试/诊断）。 */
    QStringList sourceIds() const { return m_sourceIds; }

signals:
    /*! 用户点击一条反链：携带真实来源 NoteId，供 A 调用 openNote(id)。 */
    void openRequested(const p3::NoteId &sourceId);

private:
    QLabel *m_currentLabel = nullptr;
    QLabel *m_countLabel = nullptr;
    QListWidget *m_list = nullptr;
    QLabel *m_emptyLabel = nullptr;
    QStringList m_sourceIds;
};
