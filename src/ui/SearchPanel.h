#pragma once

#include <QWidget>
#include <p3/Sprint2.h>

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

/*!
 * \brief P3 第二轮 S2-02：搜索面板（只负责界面，不实现搜索算法）。
 *
 * 用户按回车或点击“搜索”时仅发出一次 searchRequested(query)。
 * A 把查询交给 D 的 SearchIndex，成功后调用 setResults()；失败时调用 showError()。
 * 点击结果只发出真实 NoteId，打开与未保存修改确认统一走 A 的 openNote(id)。
 */
class SearchPanel final : public QWidget
{
    Q_OBJECT

public:
    explicit SearchPanel(QWidget *parent = nullptr);

    /*! 替换旧结果；空列表显示“未找到匹配笔记”。 */
    void setResults(const QList<p3::SearchHit> &hits);

    /*! 清空旧结果并显示搜索服务返回的错误。 */
    void showError(const QString &message);

signals:
    void searchRequested(const QString &query);
    void openRequested(const p3::NoteId &id);

private slots:
    void submitSearch();
    void handleInputChanged(const QString &text);

private:
    void clearResultItems();
    void setFeedback(const QString &text, const QString &state);
    void setEmptyState(const QString &text, const QString &severity);

    QLineEdit *m_input = nullptr;
    QPushButton *m_searchButton = nullptr;
    QLabel *m_feedbackLabel = nullptr;
    QListWidget *m_results = nullptr;
    QLabel *m_emptyLabel = nullptr;
    QString m_submittedQuery;
    bool m_hadNonEmptyInput = false;
};
