#include "noteditorpanel.h"

#include <QColor>
#include <QFont>
#include <QFontDatabase>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStyle>
#include <QTextCharFormat>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextDocument>
#include <QUrl>
#include <QVBoxLayout>

namespace {

const char *const kPanelStyle = R"QSS(
QWidget#noteEditorPanel {
    background-color: #F7F9FC;
    border: 1px solid #D5DFED;
    border-radius: 16px;
}
QLabel#panelTitle {
    color: #10233F;
    font-size: 21px;
    font-weight: bold;
}
QLabel#panelSubtitle {
    color: #5B6D84;
    font-size: 13px;
}
QLabel#panelHint {
    color: #6B7D94;
    font-size: 12px;
}
QLabel[role="cardCaption"] {
    color: #334862;
    font-size: 12px;
    font-weight: bold;
}
QLabel#previewStatusLabel {
    border-radius: 10px;
    padding: 5px 12px;
    font-size: 12px;
    font-weight: bold;
}
QLabel#previewStatusLabel[state="idle"] {
    color: #5B6D84;
    background-color: #EDF2F8;
    border: 1px solid #D5DFED;
}
QLabel#previewStatusLabel[state="pending"] {
    color: #92400E;
    background-color: #FFF4E5;
    border: 1px solid #F4D3A4;
}
QLabel#previewStatusLabel[state="synced"] {
    color: #166534;
    background-color: #E8F7EF;
    border: 1px solid #B7E4CA;
}
QPushButton#refreshPreviewButton {
    color: #FFFFFF;
    background-color: #2563EB;
    border: 1px solid #1D4ED8;
    border-radius: 8px;
    padding: 9px 18px;
    font-size: 14px;
    font-weight: bold;
}
QPushButton#refreshPreviewButton:hover {
    background-color: #1D4ED8;
    border-color: #1E40AF;
}
QPushButton#refreshPreviewButton:pressed {
    background-color: #1E40AF;
    border-color: #1E3A8A;
}
QPushButton#refreshPreviewButton:focus {
    border: 2px solid #93C5FD;
}
QPushButton#refreshPreviewButton:disabled {
    background-color: #CBD5E1;
    border-color: #CBD5E1;
    color: #F8FAFC;
}
QFrame#sourceCard, QFrame#previewCard {
    background-color: #FFFFFF;
    border: 1px solid #D9E3F1;
    border-radius: 12px;
}
QPlainTextEdit#noteEditor {
    color: #172B4D;
    background-color: #FCFDFF;
    border: 1px solid #E6EDF6;
    border-radius: 8px;
    padding: 8px;
    selection-background-color: #CFE0FF;
    selection-color: #172B4D;
}
QTextBrowser#markdownPreview {
    color: #1B2A41;
    background-color: #FCFDFF;
    border: 1px solid #E6EDF6;
    border-radius: 8px;
    padding: 8px;
    selection-background-color: #CFE0FF;
    selection-color: #172B4D;
}
QSplitter::handle {
    background-color: transparent;
}
)QSS";

// 在渲染后的纯文本上直接给 [[目标]] 加锚点，原文里的方括号保持可见。
// 扫描规则与 p3::MarkdownLinkExtractor 对齐；不负责解析真实 ID。
void decoratePreviewLinks(QTextDocument *document, QHash<QString, QString> *targets)
{
    targets->clear();
    const QString text = document->toPlainText();
    int searchFrom = 0;
    while (searchFrom < text.size()) {
        const int open = text.indexOf(QStringLiteral("[["), searchFrom);
        if (open < 0) {
            break;
        }
        const int close = text.indexOf(QStringLiteral("]]"), open + 2);
        if (close < 0) {
            break;
        }
        const int nested = text.indexOf(QStringLiteral("[["), open + 2);
        if (nested >= 0 && nested < close) {
            searchFrom = nested;
            continue;
        }

        const QString raw = text.mid(open + 2, close - (open + 2));
        const QString title = raw.trimmed();
        const bool valid = !title.isEmpty()
            && !raw.contains(QLatin1Char('['))
            && !raw.contains(QLatin1Char(']'))
            && !raw.contains(QLatin1Char('\n'))
            && !raw.contains(QLatin1Char('\r'));
        if (valid) {
            const QString href = QStringLiteral("p3link://note/%1").arg(targets->size());
            targets->insert(href, title);

            QTextCursor cursor(document);
            cursor.setPosition(open);
            cursor.setPosition(close + 2, QTextCursor::KeepAnchor);
            QTextCharFormat format = cursor.charFormat();
            format.setAnchor(true);
            format.setAnchorHref(href);
            format.setForeground(QColor(0x1D, 0x4E, 0xD8));
            format.setFontUnderline(true);
            format.setFontWeight(QFont::DemiBold);
            cursor.mergeCharFormat(format);
        }
        searchFrom = close + 2;
    }
}

} // namespace

NoteEditorPanel::NoteEditorPanel(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("noteEditorPanel"));
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumSize(680, 420);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 18);
    root->setSpacing(14);

    auto *titleBlock = new QVBoxLayout;
    titleBlock->setSpacing(4);
    auto *title = new QLabel(QStringLiteral("Markdown 编辑与预览"), this);
    title->setObjectName(QStringLiteral("panelTitle"));
    auto *subtitle = new QLabel(
        QStringLiteral("接收笔记正文 · 编辑原文 · 手动同步预览"), this);
    subtitle->setObjectName(QStringLiteral("panelSubtitle"));
    titleBlock->addWidget(title);
    titleBlock->addWidget(subtitle);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setObjectName(QStringLiteral("previewStatusLabel"));
    m_statusLabel->setProperty("state", QStringLiteral("idle"));
    m_statusLabel->setAlignment(Qt::AlignCenter);
    m_statusLabel->setMinimumWidth(88);

    m_refreshButton = new QPushButton(QStringLiteral("刷新预览"), this);
    m_refreshButton->setObjectName(QStringLiteral("refreshPreviewButton"));
    m_refreshButton->setCursor(Qt::PointingHandCursor);
    m_refreshButton->setToolTip(
        QStringLiteral("按当前原文重新生成预览，并把当前正文回传给主程序"));

    auto *header = new QHBoxLayout;
    header->setSpacing(10);
    header->addLayout(titleBlock);
    header->addStretch(1);
    header->addWidget(m_statusLabel, 0, Qt::AlignVCenter);
    header->addWidget(m_refreshButton, 0, Qt::AlignVCenter);
    root->addLayout(header);

    m_splitter = new QSplitter(Qt::Horizontal, this);
    m_splitter->setObjectName(QStringLiteral("editorPreviewSplitter"));
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setHandleWidth(12);

    auto *sourceCard = new QFrame(m_splitter);
    sourceCard->setObjectName(QStringLiteral("sourceCard"));
    auto *sourceLayout = new QVBoxLayout(sourceCard);
    sourceLayout->setContentsMargins(14, 12, 14, 14);
    sourceLayout->setSpacing(8);
    auto *sourceCaption = new QLabel(QStringLiteral("MARKDOWN 原文"), sourceCard);
    sourceCaption->setProperty("role", QStringLiteral("cardCaption"));
    m_editor = new QPlainTextEdit(sourceCard);
    m_editor->setObjectName(QStringLiteral("noteEditor"));
    m_editor->setAccessibleName(QStringLiteral("Markdown 原文编辑区"));
    m_editor->setPlaceholderText(QStringLiteral("在这里输入 Markdown 原文…"));
    m_editor->setFrameShape(QFrame::NoFrame);
    m_editor->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    QFont editorFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    editorFont.setPointSize(11);
    m_editor->setFont(editorFont);
    sourceLayout->addWidget(sourceCaption);
    sourceLayout->addWidget(m_editor, 1);

    auto *previewCard = new QFrame(m_splitter);
    previewCard->setObjectName(QStringLiteral("previewCard"));
    auto *previewLayout = new QVBoxLayout(previewCard);
    previewLayout->setContentsMargins(14, 12, 14, 14);
    previewLayout->setSpacing(8);
    auto *previewCaption = new QLabel(QStringLiteral("MARKDOWN 预览"), previewCard);
    previewCaption->setProperty("role", QStringLiteral("cardCaption"));
    m_preview = new QTextBrowser(previewCard);
    m_preview->setObjectName(QStringLiteral("markdownPreview"));
    m_preview->setAccessibleName(QStringLiteral("Markdown 渲染预览区"));
    m_preview->setOpenLinks(false);
    m_preview->setOpenExternalLinks(false);
    m_preview->setReadOnly(true);
    m_preview->setFrameShape(QFrame::NoFrame);
    m_preview->setPlaceholderText(
        QStringLiteral("点击右上角“刷新预览”查看 Markdown 渲染结果"));
    m_preview->document()->setDocumentMargin(14);
    QFont previewFont(QStringLiteral("Microsoft YaHei UI"));
    previewFont.setPointSize(11);
    m_preview->document()->setDefaultFont(previewFont);
    previewLayout->addWidget(previewCaption);
    previewLayout->addWidget(m_preview, 1);

    m_splitter->addWidget(sourceCard);
    m_splitter->addWidget(previewCard);
    m_splitter->setStretchFactor(0, 1);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes({520, 520});
    root->addWidget(m_splitter, 1);

    auto *hint = new QLabel(
        QStringLiteral("预览只依据当前编辑器正文；修改原文后点击“刷新预览”才会同步。"),
        this);
    hint->setObjectName(QStringLiteral("panelHint"));
    root->addWidget(hint);

    setStyleSheet(QString::fromLatin1(kPanelStyle));

    connect(m_editor, &QPlainTextEdit::textChanged,
            this, &NoteEditorPanel::handleEditorTextChanged);
    connect(m_refreshButton, &QPushButton::clicked,
            this, &NoteEditorPanel::refreshPreview);
    connect(m_preview, &QTextBrowser::anchorClicked,
            this, &NoteEditorPanel::handlePreviewLink);

    updatePreviewState();
}

QString NoteEditorPanel::markdown() const
{
    return m_editor->toPlainText();
}

bool NoteEditorPanel::isPreviewPending() const
{
    return m_loadedDocument
        && (!m_previewValid || m_editor->toPlainText() != m_renderedMarkdown);
}

void NoteEditorPanel::setMarkdown(const QString &markdown)
{
    m_loadedDocument = true;
    {
        const QSignalBlocker blocker(m_editor);
        m_editor->setPlainText(markdown);
    }
    m_editor->moveCursor(QTextCursor::Start);

    // 新正文尚未渲染，清掉上一篇预览，避免把旧内容误认为当前笔记。
    m_preview->clear();
    m_previewValid = false;
    m_renderedMarkdown.clear();
    m_linkTargets.clear();
    updatePreviewState();
}

void NoteEditorPanel::refreshPreview()
{
    const QString source = m_editor->toPlainText();
    m_loadedDocument = true;

    m_preview->document()->setMarkdown(source, QTextDocument::MarkdownDialectGitHub);
    decoratePreviewLinks(m_preview->document(), &m_linkTargets);
    m_preview->moveCursor(QTextCursor::Start);
    m_preview->verticalScrollBar()->setValue(0);

    m_renderedMarkdown = source;
    m_previewValid = true;
    updatePreviewState();
    emit previewRefreshed(source);
}

void NoteEditorPanel::handlePreviewLink(const QUrl &url)
{
    const auto it = m_linkTargets.constFind(url.toString());
    if (it != m_linkTargets.cend()) {
        // 用局部副本发射：槽函数可能立即刷新预览并清空 m_linkTargets。
        const QString title = it.value();
        emit linkActivated(title);
    }
}

void NoteEditorPanel::handleEditorTextChanged()
{
    m_loadedDocument = true;
    updatePreviewState();
}

void NoteEditorPanel::updatePreviewState()
{
    QString text;
    QString state;
    if (!m_loadedDocument) {
        text = QStringLiteral("等待正文");
        state = QStringLiteral("idle");
    } else if (isPreviewPending()) {
        text = QStringLiteral("待刷新");
        state = QStringLiteral("pending");
    } else {
        text = QStringLiteral("已同步");
        state = QStringLiteral("synced");
    }

    m_statusLabel->setText(text);
    m_statusLabel->setAccessibleName(QStringLiteral("预览状态：") + text);
    m_statusLabel->setProperty("state", state);
    m_statusLabel->style()->unpolish(m_statusLabel);
    m_statusLabel->style()->polish(m_statusLabel);
    m_statusLabel->update();
}
