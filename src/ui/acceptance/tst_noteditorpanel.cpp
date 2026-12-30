#include "mocknote.h"
#include "noteditorpanel.h"

#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextList>
#include <QtTest/QtTest>

namespace {

bool hasHeading(QTextDocument *document, const QString &text, int *level)
{
    for (QTextBlock block = document->begin(); block.isValid(); block = block.next()) {
        if (block.text().trimmed() == text) {
            if (level) {
                *level = block.blockFormat().headingLevel();
            }
            return true;
        }
    }
    return false;
}

bool hasBulletContaining(QTextDocument *document, const QString &text)
{
    for (QTextBlock block = document->begin(); block.isValid(); block = block.next()) {
        if (block.text().contains(text) && block.textList() != nullptr) {
            return true;
        }
    }
    return false;
}

} // namespace

class TestNoteEditorPanel : public QObject
{
    Q_OBJECT

private slots:
    void loadsMockAndWaitsForPreview();
    void refreshRendersHeadingAndBulletList();
    void buttonClickRefreshesEditedTitleAndSubmitsCurrentBody();
    void changingBackToRenderedTextClearsPending();
    void teacherPromptSampleRemainsSupported();
    void emptyMarkdownIsHandled();
};

void TestNoteEditorPanel::loadsMockAndWaitsForPreview()
{
    NoteEditorPanel panel;
    const QString mock = P3Acceptance::mockMarkdown();
    QCOMPARE(mock, QStringLiteral("# Qt 事件循环\n- 处理队列中的事件"));

    auto *editor = panel.findChild<QPlainTextEdit *>(QStringLiteral("noteEditor"));
    auto *preview = panel.findChild<QTextBrowser *>(QStringLiteral("markdownPreview"));
    auto *status = panel.findChild<QLabel *>(QStringLiteral("previewStatusLabel"));
    auto *refresh = panel.findChild<QPushButton *>(QStringLiteral("refreshPreviewButton"));
    QVERIFY(editor);
    QVERIFY(preview);
    QVERIFY(status);
    QVERIFY(refresh);
    QCOMPARE(refresh->text(), QStringLiteral("刷新预览"));

    // 通过共享接口指针调用，确认实现确实满足 p3::NoteEditor。
    p3::NoteEditor &contract = panel;
    QSignalSpy submitted(&panel, &NoteEditorPanel::previewRefreshed);
    contract.setMarkdown(mock);

    QCOMPARE(contract.markdown(), mock);
    QCOMPARE(editor->toPlainText(), mock);
    QCOMPARE(panel.markdown(), mock);
    QVERIFY(panel.isPreviewPending());
    QCOMPARE(status->text(), QStringLiteral("待刷新"));
    QVERIFY(preview->toPlainText().isEmpty());
    QCOMPARE(submitted.count(), 0);
}

void TestNoteEditorPanel::refreshRendersHeadingAndBulletList()
{
    NoteEditorPanel panel;
    const QString mock = P3Acceptance::mockMarkdown();
    auto *preview = panel.findChild<QTextBrowser *>(QStringLiteral("markdownPreview"));
    auto *status = panel.findChild<QLabel *>(QStringLiteral("previewStatusLabel"));
    auto *refresh = panel.findChild<QPushButton *>(QStringLiteral("refreshPreviewButton"));
    QVERIFY(preview);
    QVERIFY(status);
    QVERIFY(refresh);

    QSignalSpy submitted(&panel, &NoteEditorPanel::previewRefreshed);
    panel.setMarkdown(mock);
    QTest::mouseClick(refresh, Qt::LeftButton);

    QCOMPARE(submitted.count(), 1);
    QCOMPARE(submitted.takeFirst().at(0).toString(), mock);
    QVERIFY(!panel.isPreviewPending());
    QCOMPARE(status->text(), QStringLiteral("已同步"));

    QTextDocument *document = preview->document();
    int headingLevel = 0;
    QVERIFY(hasHeading(document, QStringLiteral("Qt 事件循环"), &headingLevel));
    QCOMPARE(headingLevel, 1);
    QVERIFY(hasBulletContaining(document, QStringLiteral("处理队列中的事件")));
    QVERIFY(!preview->toPlainText().contains(QStringLiteral("# Qt 事件循环")));
    QVERIFY(!preview->toPlainText().contains(QStringLiteral("- 处理队列中的事件")));
}

void TestNoteEditorPanel::buttonClickRefreshesEditedTitleAndSubmitsCurrentBody()
{
    NoteEditorPanel panel;
    const QString mock = P3Acceptance::mockMarkdown();
    auto *editor = panel.findChild<QPlainTextEdit *>(QStringLiteral("noteEditor"));
    auto *preview = panel.findChild<QTextBrowser *>(QStringLiteral("markdownPreview"));
    auto *status = panel.findChild<QLabel *>(QStringLiteral("previewStatusLabel"));
    auto *refresh = panel.findChild<QPushButton *>(QStringLiteral("refreshPreviewButton"));
    QVERIFY(editor);
    QVERIFY(preview);
    QVERIFY(status);
    QVERIFY(refresh);

    panel.setMarkdown(mock);
    panel.refreshPreview();
    QSignalSpy submitted(&panel, &NoteEditorPanel::previewRefreshed);

    // 像用户一样只替换第一行标题 "# Qt 事件循环" -> "# Qt 实训"。
    QTextCursor cursor = editor->textCursor();
    cursor.setPosition(0);
    cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    editor->setTextCursor(cursor);
    cursor.insertText(QStringLiteral("# Qt 实训"));

    const QString edited = QStringLiteral("# Qt 实训\n- 处理队列中的事件");
    QCOMPARE(editor->toPlainText(), edited);
    QCOMPARE(panel.markdown(), edited);
    QVERIFY(panel.isPreviewPending());
    QCOMPARE(status->text(), QStringLiteral("待刷新"));
    QVERIFY(preview->toPlainText().contains(QStringLiteral("Qt 事件循环")));
    QVERIFY(!preview->toPlainText().contains(QStringLiteral("Qt 实训")));
    QCOMPARE(submitted.count(), 0);

    QTest::mouseClick(refresh, Qt::LeftButton);

    QCOMPARE(submitted.count(), 1);
    QCOMPARE(submitted.takeFirst().at(0).toString(), edited);
    QVERIFY(!panel.isPreviewPending());
    QCOMPARE(status->text(), QStringLiteral("已同步"));
    int headingLevel = 0;
    QVERIFY(hasHeading(preview->document(), QStringLiteral("Qt 实训"), &headingLevel));
    QCOMPARE(headingLevel, 1);
    QVERIFY(hasBulletContaining(preview->document(),
                                QStringLiteral("处理队列中的事件")));
    QVERIFY(!preview->toPlainText().contains(QStringLiteral("Qt 事件循环")));
}

void TestNoteEditorPanel::changingBackToRenderedTextClearsPending()
{
    NoteEditorPanel panel;
    const QString mock = P3Acceptance::mockMarkdown();
    auto *editor = panel.findChild<QPlainTextEdit *>(QStringLiteral("noteEditor"));
    auto *status = panel.findChild<QLabel *>(QStringLiteral("previewStatusLabel"));
    QVERIFY(editor);
    QVERIFY(status);

    panel.setMarkdown(mock);
    panel.refreshPreview();
    QVERIFY(!panel.isPreviewPending());

    editor->setPlainText(QStringLiteral("# Qt 实训\n- 处理队列中的事件"));
    QVERIFY(panel.isPreviewPending());
    QCOMPARE(status->text(), QStringLiteral("待刷新"));

    editor->setPlainText(mock);
    QVERIFY(!panel.isPreviewPending());
    QCOMPARE(status->text(), QStringLiteral("已同步"));
}

void TestNoteEditorPanel::teacherPromptSampleRemainsSupported()
{
    NoteEditorPanel panel;
    const QString teacherMock = P3Acceptance::teacherPromptMockMarkdown();
    QCOMPARE(teacherMock, QStringLiteral("# Qt 信号槽\n\n- 信号与槽的连接"));
    auto *preview = panel.findChild<QTextBrowser *>(QStringLiteral("markdownPreview"));
    auto *refresh = panel.findChild<QPushButton *>(QStringLiteral("refreshPreviewButton"));
    QVERIFY(preview);
    QVERIFY(refresh);

    QSignalSpy submitted(&panel, &NoteEditorPanel::previewRefreshed);
    panel.setMarkdown(teacherMock);
    QTest::mouseClick(refresh, Qt::LeftButton);

    QCOMPARE(submitted.count(), 1);
    QCOMPARE(submitted.takeFirst().at(0).toString(), teacherMock);
    int headingLevel = 0;
    QVERIFY(hasHeading(preview->document(), QStringLiteral("Qt 信号槽"), &headingLevel));
    QCOMPARE(headingLevel, 1);
    QVERIFY(hasBulletContaining(preview->document(),
                                QStringLiteral("信号与槽的连接")));
}

void TestNoteEditorPanel::emptyMarkdownIsHandled()
{
    NoteEditorPanel panel;
    auto *refresh = panel.findChild<QPushButton *>(QStringLiteral("refreshPreviewButton"));
    auto *status = panel.findChild<QLabel *>(QStringLiteral("previewStatusLabel"));
    QVERIFY(refresh);
    QVERIFY(status);

    QSignalSpy submitted(&panel, &NoteEditorPanel::previewRefreshed);
    panel.setMarkdown(QString());
    QVERIFY(panel.isPreviewPending());
    QTest::mouseClick(refresh, Qt::LeftButton);

    QCOMPARE(submitted.count(), 1);
    QCOMPARE(submitted.takeFirst().at(0).toString(), QString());
    QVERIFY(!panel.isPreviewPending());
    QCOMPARE(status->text(), QStringLiteral("已同步"));
}

QTEST_MAIN(TestNoteEditorPanel)
#include "tst_noteditorpanel.moc"
