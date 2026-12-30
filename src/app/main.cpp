#include "MainWindow.h"
#include "FileNoteStore.h"
#include "NoteGraphBuilder.h"
#include "SqliteSearchIndex.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QMessageBox>
#include <QStandardPaths>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("P3KnowledgeBase"));
    app.setApplicationDisplayName(QStringLiteral("P3 知识库"));

    QCommandLineParser parser;
    parser.addHelpOption();
    const QCommandLineOption libraryOption(QStringLiteral("library"),
                                           QStringLiteral("使用指定的本地知识库目录。"),
                                           QStringLiteral("目录"));
    parser.addOption(libraryOption);
    parser.process(app);

    QString libraryPath = parser.value(libraryOption);
    if (!parser.isSet(libraryOption)) {
        const QString dataPath = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        if (!dataPath.isEmpty()) {
            libraryPath = QDir(dataPath).filePath(QStringLiteral("notes"));
            QDir().mkpath(libraryPath);
        }
    }
    if (libraryPath.isEmpty() || !QDir(libraryPath).exists()) {
        QMessageBox::warning(nullptr, QStringLiteral("无法打开知识库"),
                             QStringLiteral("请选择已存在的知识库目录。"));
        return 1;
    }

    const QString absolutePath = QDir(libraryPath).absolutePath();
    p3::FileNoteStore store(absolutePath);
    p3::NoteGraphBuilder graphBuilder;
    p3::SqliteSearchIndex searchIndex;
    MainWindow window(store, absolutePath, SnapshotConsumers{&searchIndex, &graphBuilder});
    window.show();
    return app.exec();
}
