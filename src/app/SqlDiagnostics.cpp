#include "SqlDiagnostics.h"
#include "SqlCheck.h"

#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

void showSqlDiagnostics(QWidget* parent, const p3::SqlProbe& index, bool current)
{
    QDialog dialog(parent);
    dialog.setObjectName("sqlDialog");
    dialog.setWindowTitle(QStringLiteral("SQLite 自检"));
    dialog.setMinimumWidth(610);
    dialog.setStyleSheet(R"(
        QDialog#sqlDialog { background: white; }
        QLabel { color: #213957; font-size: 14px; }
        QLabel#heading { color: #112c50; font-size: 22px; font-weight: bold; }
        QLabel#description { color: #536b89; font-size: 13px; }
        QLabel#driverOutput { color: #daffff; background: #142e50; padding: 14px; border-radius: 8px;
            font-family: Consolas, monospace; font-size: 15px; }
        QFrame#steps { background: #f5f8fd; border: 1px solid #e1e9f5; border-radius: 10px; }
        QLabel#step { font-weight: bold; color: #18437e; }
        QPushButton { background: white; color: #224578; border: 1px solid #ccdaeb;
            padding: 7px 15px; font-size: 14px; border-radius: 7px; }
        QPushButton:hover { background: #edf4ff; }
        QPushButton#closeCheck { color: white; background: #245cda; border-color: #245cda; }
    )");
    auto* column = new QVBoxLayout(&dialog);
    column->setContentsMargins(24, 22, 24, 20);
    column->setSpacing(15);
    auto label = [](QString text, const char* name) {
        auto* field = new QLabel;
        field->setObjectName(name);
        field->setTextFormat(Qt::PlainText);
        field->setText(text);
        field->setTextInteractionFlags(Qt::TextSelectableByMouse);
        return field;
    };
    auto* top = new QHBoxLayout;
    top->addWidget(label(QStringLiteral("SQLite 运行时自检"), "heading"));
    top->addStretch();
    auto* status = label({}, "sqlStatus");
    top->addWidget(status, 0, Qt::AlignVCenter);
    column->addLayout(top);
    column->addWidget(label(QStringLiteral("服务端链接   Qt6::Sql      /      运行时驱动   QSQLITE"), "description"));
    auto* output = label({}, "driverOutput");
    output->setWordWrap(true);
    column->addWidget(output);
    auto* box = new QFrame;
    box->setObjectName("steps");
    auto* grid = new QGridLayout(box);
    grid->setContentsMargins(16, 17, 16, 17);
    grid->setHorizontalSpacing(22);
    grid->setVerticalSpacing(18);
    grid->setColumnStretch(1, 1);
    auto step = [&](int row, const QString& name, const char* id) {
        grid->addWidget(label(name, "step"), row, 0);
        auto* info = label({}, id);
        info->setWordWrap(true);
        grid->addWidget(info, row, 1);
        return info;
    };
    auto* driver = step(0, QStringLiteral("01   驱动检测"), "driverState");
    auto* file = step(1, QStringLiteral("02   创建库文件"), "checkFile");
    auto* read = step(2, QStringLiteral("03   重开并读表"), "checkRead");
    auto* live = step(3, QStringLiteral("04   当前搜索索引"), "liveIndex");
    column->addWidget(box);
    auto* error = label({}, "sqlError");
    error->setWordWrap(true);
    error->setStyleSheet("color:#af2d22;");
    column->addWidget(error);
    auto* note = label(QStringLiteral("第 2、3 步使用临时文件，检查后自动清理。第 4 步直接查询当前内存索引。\n笔记正文保存在 Markdown 文件中，检查不会改动笔记。"), "description");
    note->setWordWrap(true);
    column->addWidget(note);
    auto* buttons = new QHBoxLayout;
    auto* copy = new QPushButton(QStringLiteral("复制结果"));
    auto* retry = new QPushButton(QStringLiteral("重新检测"));
    retry->setObjectName("sqlRetry");
    auto* close = new QPushButton(QStringLiteral("完成"));
    close->setObjectName("closeCheck");
    close->setDefault(true);
    buttons->addWidget(copy);
    buttons->addStretch();
    buttons->addWidget(retry);
    buttons->addWidget(close);
    column->addLayout(buttons);
    QString report;
    const auto run = [&] {
        const auto result = index.checkSql(current);
        report = result.report();
        copy->setText(QStringLiteral("复制结果"));
        status->setText(result.ok() ? QStringLiteral("检查通过") : QStringLiteral("检查未通过"));
        status->setStyleSheet(result.ok() ?
            "color:#066949;background:#e4f6ef;border-radius:6px;padding:5px 11px;font-weight:bold;" :
            "color:#b12d22;background:#ffefe9;border-radius:6px;padding:5px 11px;font-weight:bold;");
        output->setText("QSqlDatabase::drivers() = " + result.driverText());
        driver->setText(!result.drivers.contains("QSQLITE") ? QStringLiteral("未找到 QSQLITE") :
            (result.version.isEmpty() ? QStringLiteral("已发现 QSQLITE") :
             QStringLiteral("QSQLITE 已加载  ·  SQLite %1").arg(result.version)));
        const auto show = [](QLabel* info, const QString& value) {
            info->setText(value.isEmpty() ? QStringLiteral("未完成") : value);
        };
        show(file, result.fileResult);
        show(read, result.rowResult);
        show(live, result.indexResult);
        error->setText(result.error);
        error->setVisible(!result.error.isEmpty());
        column->activate();
        dialog.resize(dialog.minimumWidth(), column->totalHeightForWidth(dialog.minimumWidth()));
    };
    QObject::connect(copy, &QPushButton::clicked, &dialog, [&] {
        QApplication::clipboard()->setText(report);
        copy->setText(QStringLiteral("已复制"));
    });
    QObject::connect(retry, &QPushButton::clicked, &dialog, run);
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    run();
    dialog.exec();
}
