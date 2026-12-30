#pragma once

#include <p3/Contracts.h>

namespace p3 {

struct SearchHit {
    NoteId id;
    QString title;
    QString snippet;
};

class SearchIndex {
public:
    virtual ~SearchIndex() = default;
    [[nodiscard]] virtual StorageStatus rebuild(const QList<Note>& notes) = 0;
    [[nodiscard]] virtual StorageResult<QList<SearchHit>> search(const QString& query) const = 0;
};

struct LinkEdge {
    NoteId sourceId;
    NoteId targetId;
};

struct MissingLink {
    NoteId sourceId;
    QString targetTitle;
};

struct LinkGraph {
    QList<NoteSummary> nodes;
    QList<LinkEdge> edges;
    QList<MissingLink> missing;
};

class LinkGraphBuilder {
public:
    virtual ~LinkGraphBuilder() = default;
    [[nodiscard]] virtual LinkGraph build(const QList<Note>& notes) const = 0;
};

} // namespace p3
