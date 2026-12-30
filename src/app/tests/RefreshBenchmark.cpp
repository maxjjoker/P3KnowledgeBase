#include "FileNoteStore.h"
#include "NoteGraphBuilder.h"
#include "SavedNoteSnapshot.h"
#include "SqliteSearchIndex.h"

#include <QCoreApplication>
#include <QTextStream>
#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <algorithm>

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    QTemporaryDir temp;
    if (!temp.isValid()) return 1;
    constexpr int count = 200;
    for (int i = 0; i < count; ++i) {
        QFile file(temp.filePath(QStringLiteral("Note%1.md").arg(i)));
        const auto text = QStringLiteral("# Sample\n\n[[Note%1]]\n\n").arg((i+1) % count).toUtf8()
                        + QByteArray(1024, 'x');
        if (!file.open(QIODevice::NewOnly | QIODevice::WriteOnly) || file.write(text) != text.size())
            return 2;
    }
    p3::FileNoteStore store(temp.path());
    p3::NoteGraphBuilder graph;
    p3::SqliteSearchIndex index;
    SavedNoteSnapshot snapshot({&index, &graph});
    QList<qint64> times;
    for (int run = 0; run < 4; ++run) {
        QElapsedTimer timer;
        timer.start();
        const auto status = snapshot.refresh(store);
        const auto elapsed = timer.nsecsElapsed() / 1000;
        if (!status.ok() || snapshot.graph().edges.size() != count ||
            index.indexedNoteCount() != count) return 3;
        if (run) times.append(elapsed);
    }
    QTextStream output(stdout);
    output << "200 files, full refresh (disk + SQLite + graph), us: ";
    for (auto us : times) output << us << " ";
    std::sort(times.begin(), times.end());
    output << "median, us: " << times[1] << Qt::endl;
    return 0;
}
