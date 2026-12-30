#pragma once

#include <QWidget>
#include <QHash>
#include <p3/Contracts.h>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QSplitter;
class QTextBrowser;
class QUrl;

/*!
 * \brief 可嵌入的 Markdown 编辑与预览面板（P3 / B / S1-02）。
 *
 * 实现 A 交付基线（P3KnowledgeBase.zip）中的共享接口 p3::NoteEditor：
 * setMarkdown() 接收新正文，markdown() 返回编辑区当前完整文本（含未保存修改）。
 * 本组件只处理界面，不访问文件系统，不持有存储、双链、图谱或主窗口对象。
 * previewRefreshed() 是 B 为手动预览增加的界面信号，不改变 p3::NoteEditor 契约。
 */
class NoteEditorPanel final : public QWidget, public p3::NoteEditor
{
    Q_OBJECT

public:
    explicit NoteEditorPanel(QWidget *parent = nullptr);

    /*! 返回编辑器中的当前 Markdown 原文（可能尚未刷新预览）。 */
    QString markdown() const override;

    /*! 当前原文是否还没有对应的最新预览。 */
    bool isPreviewPending() const;

    void insertAttachment(const QString &relativePath);

public slots:
    /*!
     * 接收一条笔记正文，显示在左侧原文区并清空旧预览等待刷新。
     * 该入口不发射 previewRefreshed()，避免把程序化加载误当成用户提交。
     */
    void setMarkdown(const QString &markdown) override;

    /*!
     * 将当前原文渲染到右侧预览区，并把同一份正文通过
     * previewRefreshed() 交给主程序。按钮点击也调用本槽。
     */
    void refreshPreview();

signals:
    /*! 预览完成；参数是渲染时的完整当前正文，供主程序保存或编排。 */
    void previewRefreshed(const QString &markdown);

    /*!
     * S2-07：点击预览中的 [[双链]] 时发出，参数为去掉首尾空白后的原始目标标题。
     * B 不解析真实 ID、不判断缺页，由 A 的 openNote(id) 统一处理提示与未保存确认。
     */
    void linkActivated(const QString &title);

    void importAttachmentRequested();
    void attachmentActivated(const QString &relativePath);

private slots:
    void handleEditorTextChanged();

private:
    void handlePreviewLink(const QUrl &url);
    void updatePreviewState();

    QSplitter *m_splitter = nullptr;
    QPlainTextEdit *m_editor = nullptr;
    QTextBrowser *m_preview = nullptr;
    QPushButton *m_refreshButton = nullptr;
    QLabel *m_statusLabel = nullptr;

    bool m_loadedDocument = false;
    bool m_previewValid = false;
    QString m_renderedMarkdown;
    QHash<QString, QString> m_linkTargets;
};
