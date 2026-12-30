#include "SearchPanel.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

namespace {

const char *const kSearchStyle = R"QSS(
QWidget#searchPanel {
    background-color: #F7F9FC;
    border: 1px solid #D5DFED;
    border-radius: 16px;
}
QLabel#searchTitle {
    color: #10233F;
    font-size: 18px;
    font-weight: bold;
}
QLabel#searchSubtitle {
    color: #5B6D84;
    font-size: 12px;
}
QLabel#searchFeedbackLabel {
    color: #52627A;
    font-size: 12px;
    padding: 2px 0;
}
QLabel#searchFeedbackLabel[state="normal"] {
    color: #166534;
    font-weight: bold;
}
QLabel#searchFeedbackLabel[state="error"] {
    color: #B42318;
    font-weight: bold;
}
QLineEdit#searchInput {
    color: #172B4D;
    background-color: #FFFFFF;
    border: 1px solid #CBD8E8;
    border-radius: 8px;
    padding: 8px 10px;
    font-size: 14px;
    selection-background-color: #CFE0FF;
    selection-color: #172B4D;
}
QLineEdit#searchInput:focus {
    border: 1px solid #2563EB;
}
QPushButton#searchButton {
    color: #FFFFFF;
    background-color: #2563EB;
    border: 1px solid #1D4ED8;
    border-radius: 8px;
    padding: 8px 14px;
    font-size: 13px;
    font-weight: bold;
}
QPushButton#searchButton:hover {
    background-color: #1D4ED8;
}
QPushButton#searchButton:pressed {
    background-color: #1E40AF;
}
QListWidget#searchResults {
    background-color: transparent;
    border: none;
    outline: 0;
    color: #172B4D;
}
QListWidget#searchResults::item {
    background-color: #FFFFFF;
    border: 1px solid #DDE6F2;
    border-radius: 10px;
    margin: 3px 0;
    padding: 0;
}
QListWidget#searchResults::item:hover,
QListWidget#searchResults::item:selected {
    background-color: #EFF6FF;
    border: 1px solid #93C5FD;
}
QWidget#searchResultCard {
    background-color: transparent;
}
QLabel#searchResultTitle {
    color: #123B6D;
    font-size: 14px;
    font-weight: bold;
}
QLabel#searchResultSnippet {
    color: #52627A;
    font-size: 12px;
}
QLabel#searchEmptyLabel {
    color: #6B7D94;
    font-size: 13px;
    padding: 16px 6px;
}
QLabel#searchEmptyLabel[severity="error"] {
    color: #B42318;
}
)QSS";

} // namespace

SearchPanel::SearchPanel(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("searchPanel"));
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumWidth(280);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(8);

    auto *title = new QLabel(QStringLiteral("搜索笔记"), this);
    title->setObjectName(QStringLiteral("searchTitle"));
    auto *subtitle = new QLabel(QStringLiteral("标题与正文 · 按回车或点“搜索”"), this);
    subtitle->setObjectName(QStringLiteral("searchSubtitle"));
    root->addWidget(title);
    root->addWidget(subtitle);

    auto *searchRow = new QHBoxLayout;
    searchRow->setSpacing(8);
    m_input = new QLineEdit(this);
    m_input->setObjectName(QStringLiteral("searchInput"));
    m_input->setAccessibleName(QStringLiteral("搜索关键词"));
    m_input->setClearButtonEnabled(true);
    m_input->setPlaceholderText(QStringLiteral("输入关键词，例如：队列"));
    m_searchButton = new QPushButton(QStringLiteral("搜索"), this);
    m_searchButton->setObjectName(QStringLiteral("searchButton"));
    m_searchButton->setAccessibleName(QStringLiteral("搜索按钮"));
    m_searchButton->setCursor(Qt::PointingHandCursor);
    searchRow->addWidget(m_input, 1);
    searchRow->addWidget(m_searchButton);
    root->addLayout(searchRow);

    m_feedbackLabel = new QLabel(this);
    m_feedbackLabel->setObjectName(QStringLiteral("searchFeedbackLabel"));
    m_feedbackLabel->setProperty("state", QStringLiteral("idle"));
    root->addWidget(m_feedbackLabel);

    m_results = new QListWidget(this);
    m_results->setObjectName(QStringLiteral("searchResults"));
    m_results->setAccessibleName(QStringLiteral("搜索结果列表"));
    m_results->setSelectionMode(QAbstractItemView::SingleSelection);
    m_results->setMouseTracking(true);
    m_results->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_results->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    root->addWidget(m_results, 1);

    m_emptyLabel = new QLabel(this);
    m_emptyLabel->setObjectName(QStringLiteral("searchEmptyLabel"));
    m_emptyLabel->setTextFormat(Qt::PlainText);
    m_emptyLabel->setProperty("severity", QStringLiteral("hint"));
    m_emptyLabel->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    m_emptyLabel->setWordWrap(true);
    root->addWidget(m_emptyLabel, 1);

    setStyleSheet(QString::fromLatin1(kSearchStyle));
    clearResultItems();
    setFeedback(QStringLiteral("等待搜索"), QStringLiteral("idle"));
    setEmptyState(QStringLiteral("输入关键词后按回车，结果会显示在这里。"), QStringLiteral("hint"));
    m_results->hide();

    connect(m_input, &QLineEdit::returnPressed, this, &SearchPanel::submitSearch);
    connect(m_searchButton, &QPushButton::clicked, this, &SearchPanel::submitSearch);
    connect(m_input, &QLineEdit::textChanged, this, &SearchPanel::handleInputChanged);
    connect(m_results, &QListWidget::itemClicked, this,
            [this](QListWidgetItem *item) {
                if (!item) {
                    return;
                }
                const p3::NoteId id = item->data(Qt::UserRole).toString();
                if (!id.isEmpty()) {
                    emit openRequested(id);
                }
            });
}

void SearchPanel::setResults(const QList<p3::SearchHit> &hits)
{
    clearResultItems();
    if (hits.isEmpty()) {
        m_results->hide();
        setEmptyState(QStringLiteral("没有找到匹配的笔记。"), QStringLiteral("empty"));
        setFeedback(QStringLiteral("找到 0 条笔记"), QStringLiteral("idle"));
        return;
    }

    m_emptyLabel->hide();
    m_results->show();
    for (const p3::SearchHit &hit : hits) {
        const QString title = hit.title.trimmed().isEmpty() ? hit.id : hit.title;
        auto *item = new QListWidgetItem(m_results);
        // 只由自定义卡片绘制文字，避免 QListWidget 再画一遍默认 item 文本。
        // 可访问性名称另存，供辅助技术和自动化读取。
        item->setData(Qt::AccessibleTextRole, title);
        item->setData(Qt::UserRole, hit.id);
        item->setData(Qt::UserRole + 1, hit.title);
        item->setData(Qt::UserRole + 2, hit.snippet);
        item->setToolTip(hit.snippet);

        auto *card = new QWidget(m_results);
        card->setObjectName(QStringLiteral("searchResultCard"));
        // 鼠标事件穿透卡片，点击任意文字都落到 QListWidget 的同一项上。
        card->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(12, 9, 12, 9);
        cardLayout->setSpacing(3);
        auto *titleLabel = new QLabel(title, card);
        titleLabel->setObjectName(QStringLiteral("searchResultTitle"));
        titleLabel->setTextFormat(Qt::PlainText);
        auto *snippetLabel = new QLabel(
            hit.snippet.trimmed().isEmpty() ? QStringLiteral("（无摘要）") : hit.snippet.trimmed(),
            card);
        snippetLabel->setObjectName(QStringLiteral("searchResultSnippet"));
        snippetLabel->setTextFormat(Qt::PlainText);
        snippetLabel->setWordWrap(true);
        cardLayout->addWidget(titleLabel);
        cardLayout->addWidget(snippetLabel);
        item->setSizeHint(card->sizeHint());
        m_results->setItemWidget(item, card);
    }
    setFeedback(QStringLiteral("找到 %1 条笔记").arg(hits.size()), QStringLiteral("normal"));
}

void SearchPanel::showError(const QString &message)
{
    clearResultItems();
    m_results->hide();
    setEmptyState(message.trimmed().isEmpty() ? QStringLiteral("搜索失败，请稍后重试。") : message,
                  QStringLiteral("error"));
    setFeedback(QStringLiteral("搜索失败"), QStringLiteral("error"));
}

void SearchPanel::submitSearch()
{
    const QString query = m_input->text().trimmed();
    m_submittedQuery = query;
    if (query.isEmpty()) {
        clearResultItems();
        m_results->hide();
        setEmptyState(QStringLiteral("请输入关键词后再搜索。"), QStringLiteral("hint"));
        setFeedback(QStringLiteral("等待搜索"), QStringLiteral("idle"));
    }
    emit searchRequested(query);
}

void SearchPanel::handleInputChanged(const QString &text)
{
    const QString query = text.trimmed();
    const bool cleared = query.isEmpty() && m_hadNonEmptyInput;
    m_hadNonEmptyInput = !query.isEmpty();
    if (!cleared && (m_submittedQuery.isEmpty() || m_submittedQuery == query)) {
        return;
    }

    // 编辑已提交的词时先撤销该查询。之后打字不发查询，直到再次提交。
    m_submittedQuery.clear();
    clearResultItems();
    m_results->hide();
    setEmptyState(query.isEmpty() ? QStringLiteral("输入关键词后按回车，结果会显示在这里。")
                                  : QStringLiteral("关键词已修改，按回车重新搜索。"),
                  QStringLiteral("hint"));
    setFeedback(QStringLiteral("等待搜索"), QStringLiteral("idle"));
    emit searchRequested(QString());
}

void SearchPanel::clearResultItems()
{
    m_results->clear();
}

void SearchPanel::setFeedback(const QString &text, const QString &state)
{
    m_feedbackLabel->setText(text);
    m_feedbackLabel->setAccessibleName(QStringLiteral("搜索状态：") + text);
    m_feedbackLabel->setProperty("state", state);
    m_feedbackLabel->style()->unpolish(m_feedbackLabel);
    m_feedbackLabel->style()->polish(m_feedbackLabel);
    m_feedbackLabel->update();
}

void SearchPanel::setEmptyState(const QString &text, const QString &severity)
{
    m_emptyLabel->setText(text);
    m_emptyLabel->setProperty("severity", severity);
    m_emptyLabel->style()->unpolish(m_emptyLabel);
    m_emptyLabel->style()->polish(m_emptyLabel);
    m_emptyLabel->show();
    m_emptyLabel->update();
}
