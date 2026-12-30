#include "NoteGraphBuilder.h"

#include <QHash>
#include <QSet>

namespace p3 {
namespace {

// 按 SPEC.md：ID 与目标标题均按 toCaseFolded() 比较，输出保留真实 ID。
QString foldedKey(const QString& text)
{
    return text.trimmed().toCaseFolded();
}

} // namespace

LinkGraph NoteGraphBuilder::build(const QList<Note>& notes) const
{
    LinkGraph graph;
    graph.nodes.reserve(notes.size());

    QHash<QString, NoteId> realIdByFolded;
    realIdByFolded.reserve(notes.size());
    for (const Note& note : notes) {
        graph.nodes.append(NoteSummary{note.id, note.title});
        const QString key = foldedKey(note.id);
        if (!realIdByFolded.contains(key)) {
            realIdByFolded.insert(key, note.id);
        }
    }

    QSet<QPair<NoteId, NoteId>> seenEdges;
    for (const Note& note : notes) {
        const QStringList targetTitles = m_extractor.extractLinks(note.markdown);
        for (const QString& title : targetTitles) {
            const auto it = realIdByFolded.constFind(foldedKey(title));
            if (it == realIdByFolded.constEnd()) {
                graph.missing.append(MissingLink{note.id, title});
                continue;
            }
            const NoteId& targetId = it.value();
            const QPair<NoteId, NoteId> edge{note.id, targetId};
            if (!seenEdges.contains(edge)) {
                seenEdges.insert(edge);
                graph.edges.append(LinkEdge{note.id, targetId});
            }
        }
    }
    return graph;
}

} // namespace p3
