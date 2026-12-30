#include "BacklinksPanel.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QSet>
#include <QStyle>
#include <QVBoxLayout>

namespace {

const char *const kBacklinksStyle = R"QSS(
QWidget#backlinksPanel {
    background-color: #F7F9FC;
    border: 1px solid #D5DFED;
    border-radius: 16px;
}
QLabel#backlinksTitle {
    color: #10233F;
    font-size: 17px;
    font-weight: bold;
}
QLabel#backlinksCurrentLabel {
    color: #52627A;
    font-size: 12px;
}
QLabel#backlinksCountLabel {
    color: #1E40AF;
    background-color: #DBEAFE;
    border: 1px solid #BFDBFE;
    border-radius: 9px;
    padding: 2px 9px;
    font-size: 12px;
    font-weight: bold;
}
QListWidget#backlinksList {
    background-color: transparent;
    border: none;
    outline: 0;
    color: #17385F;
    font-size: 14px;
}
QListWidget#backlinksList::item {
    background-color: #FFFFFF;
    border: 1px solid #DCE6F3;
    border-radius: 8px;
    margin: 3px 0;
    padding: 9px 12px;
}
QListWidget#backlinksList::item:hover,
QListWidget#backlinksList::item:selected {
    background-color: #EFF6FF;
    border-color: #93C5FD;
    color: #1E40AF;
}
QLabel#backlinksEmptyLabel {
    color: #6B7D94;
    font-size: 13px;
    padding: 14px 4px;
}
)QSS";

} // namespace

BacklinksPanel::BacklinksPanel(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("backlinksPanel"));
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumWidth(280);
    setMinimumHeight(180);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(8);

    auto *header = new QHBoxLayout;
    header->setSpacing(8);
    auto *title = new QLabel(QStringLiteral("反向链接"), this);
    title->setObjectName(QStringLiteral("backlinksTitle"));
    m_countLabel = new QLabel(QStringLiteral("0 条"), this);
    m_countLabel->setObjectName(QStringLiteral("backlinksCountLabel"));
    m_countLabel->setAlignment(Qt::AlignCenter);
    header->addWidget(title);
    header->addStretch(1);
    header->addWidget(m_countLabel);
    root->addLayout(header);

    m_currentLabel = new QLabel(QStringLiteral("当前笔记：未选择"), this);
    m_currentLabel->setObjectName(QStringLiteral("backlinksCurrentLabel"));
    m_currentLabel->setWordWrap(true);
    root->addWidget(m_currentLabel);

    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("backlinksList"));
    m_list->setAccessibleName(QStringLiteral("反向链接来源列表"));
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    root->addWidget(m_list, 1);

    m_emptyLabel = new QLabel(this);
    m_emptyLabel->setObjectName(QStringLiteral("backlinksEmptyLabel"));
    m_emptyLabel->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    m_emptyLabel->setWordWrap(true);
    root->addWidget(m_emptyLabel, 1);

    setStyleSheet(QString::fromLatin1(kBacklinksStyle));
    connect(m_list, &QListWidget::itemClicked, this,
            [this](QListWidgetItem *item) {
                if (!item) {
                    return;
                }
                const p3::NoteId sourceId = item->data(Qt::UserRole).toString();
                if (!sourceId.isEmpty()) {
                    emit openRequested(sourceId);
                }
            });

    setBacklinks(QString(), p3::LinkGraph{});
}

void BacklinksPanel::setBacklinks(const p3::NoteId &currentId, const p3::LinkGraph &graph)
{
    m_sourceIds.clear();
    m_list->clear();
    m_currentLabel->setText(
        currentId.isEmpty() ? QStringLiteral("当前笔记：未选择")
                            : QStringLiteral("当前笔记：%1").arg(currentId));

    QSet<QString> seen;
    if (!currentId.isEmpty()) {
        for (const p3::LinkEdge &edge : graph.edges) {
            if (edge.targetId != currentId || edge.sourceId.isEmpty()
                || seen.contains(edge.sourceId)) {
                continue;
            }
            seen.insert(edge.sourceId);
            m_sourceIds.append(edge.sourceId);
        }
    }

    m_countLabel->setText(QStringLiteral("%1 条").arg(m_sourceIds.size()));
    if (m_sourceIds.isEmpty()) {
        m_list->hide();
        m_emptyLabel->setText(currentId.isEmpty()
                                  ? QStringLiteral("打开一篇笔记后查看它的反向链接。")
                                  : QStringLiteral("当前笔记没有反向链接。"));
        m_emptyLabel->show();
        return;
    }

    m_emptyLabel->hide();
    for (const p3::NoteId &sourceId : m_sourceIds) {
        auto *item = new QListWidgetItem(sourceId, m_list);
        item->setData(Qt::UserRole, sourceId);
        item->setToolTip(QStringLiteral("点击打开来源笔记《%1》").arg(sourceId));
    }
    m_list->show();
}
