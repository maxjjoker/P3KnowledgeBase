#include "NoteGraphBuilder.h"

#include <QHash>

namespace p3 {
namespace {

// 按 SPEC.md：ID 与目标标题均按 toCaseFolded() 比较，输出保留真实 ID。
QString foldedKey(const QString& text)
{
    return text.trimmed().toCaseFolded();
}

bool hasEdge(const QList<LinkEdge>& edges, const NoteId& sourceId, const NoteId& targetId)
{
    for (const LinkEdge& edge : edges) {
        if (edge.sourceId == sourceId && edge.targetId == targetId) {
            return true;
        }
    }
    return false;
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

    for (const Note& note : notes) {
        const QStringList targetTitles = m_extractor.extractLinks(note.markdown);
        for (const QString& title : targetTitles) {
            const auto it = realIdByFolded.constFind(foldedKey(title));
            if (it == realIdByFolded.constEnd()) {
                graph.missing.append(MissingLink{note.id, title});
                continue;
            }
            const NoteId& targetId = it.value();
            if (!hasEdge(graph.edges, note.id, targetId)) {
                graph.edges.append(LinkEdge{note.id, targetId});
            }
        }
    }
    return graph;
}

} // namespace p3
