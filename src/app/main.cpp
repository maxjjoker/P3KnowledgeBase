#include "MainWindow.h"
#include "Client.h"
#include "ForceDirectedLayout.h"

#include <QApplication>
#include <QDebug>
#include <QPushButton>
#include <QCoreApplication>
#include <QTimer>
#include <cstdio>
#include <QCommandLineParser>
#include <QDir>
#include <QMessageBox>
#include <QStandardPaths>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("P3KnowledgeBase"));
    app.setApplicationVersion(QStringLiteral("0.5.0"));
    app.setApplicationDisplayName(QStringLiteral("P3 知识库"));

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption libraryOption(QStringLiteral("library"),
                                           QStringLiteral("使用指定的本地知识库目录。"),
                                           QStringLiteral("目录"));
    parser.addOption(libraryOption);
    parser.addOption({"show-sql", QStringLiteral("启动后打开 SQLite 自检窗口。")});
    parser.addOption({"check-sql", QStringLiteral("向标准输出写入 SQLite 自检结果并退出。")});
    parser.addOption({"server","连接独立启动的 P3Server","endpoint"});
    parser.process(app);


    QString libraryPath = parser.value(libraryOption);
    if (!parser.isSet(libraryOption) && !parser.isSet("server")) {
        const QString dataPath = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        if (!dataPath.isEmpty()) {
            libraryPath = QDir(dataPath).filePath(QStringLiteral("notes"));
            QDir().mkpath(libraryPath);
        }
    }
    const bool cli=parser.isSet("check-sql");
    auto fail=[&](const QString& text) {
        if (cli) std::fprintf(stderr,"%s\n",text.toUtf8().constData());
        else QMessageBox::warning(nullptr,"无法连接知识库",text);
        return 1;
    };
    if (parser.isSet("server") && parser.value("server").isEmpty()) return fail("缺少服务连接名称。");
    if ((!parser.isSet("server") || parser.isSet(libraryOption))
        && (libraryPath.isEmpty() || !QDir(libraryPath).exists()))
        return fail("请选择已存在的知识库目录。");
    p3::Client client(libraryPath.isEmpty()?QString():QDir(libraryPath).absolutePath(),parser.value("server"));
    if (!client.connectService()) return fail(client.errorMessage());
    p3::ForceDirectedLayout layout;
    if (cli) {
        SavedNoteSnapshot snapshot;
        const auto read=snapshot.refresh(client);
        const auto check=client.checkSql(read.ok());
        const auto output=(QString("P3KnowledgeBase PID %1 -> P3Server PID %2\n")
            .arg(app.applicationPid()).arg(client.serverPid())+check.report()+'\n'+read.message+'\n').toUtf8();
        std::fwrite(output.constData(),1,output.size(),stdout);
        return check.ok() && read.ok()?0:2;
    }
    MainWindow window(client,client.library(),{}, {&layout,&client});
    window.show();
    if (parser.isSet("show-sql")) {
        auto* button = window.findChild<QPushButton*>("sqlCheckButton");
        if (button) QTimer::singleShot(0, button, &QPushButton::click);
    }
    return app.exec();
}
