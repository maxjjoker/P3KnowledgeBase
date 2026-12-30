#pragma once

#include <p3/Sprint2.h>

// The application owns the services. They may be connected independently.
struct SnapshotConsumers {
    p3::SearchIndex* search = nullptr;
    const p3::LinkGraphBuilder* graph = nullptr;
};

class SnapshotSource {
public:
    virtual ~SnapshotSource() = default;
    virtual p3::StorageStatus fetch(QList<p3::NoteSummary>&, QList<p3::Note>&, p3::LinkGraph&) const = 0;
    virtual p3::StorageResult<QList<p3::SearchHit>> query(const QString&) const = 0;
};

class SavedNoteSnapshot {
public:
    explicit SavedNoteSnapshot(SnapshotConsumers consumers = {});

    [[nodiscard]] p3::StorageStatus refresh(const p3::NoteStore& store);
    [[nodiscard]] p3::StorageResult<QList<p3::SearchHit>> search(const QString& query) const;
    [[nodiscard]] bool isCurrent() const { return m_current; }
    [[nodiscard]] const QList<p3::Note>& notes() const { return m_notes; }
    [[nodiscard]] const p3::LinkGraph& graph() const { return m_graph; }

    // Keep usable list entries accessible even if one body cannot be read.
    [[nodiscard]] const QList<p3::NoteSummary>& catalog() const { return m_catalog; }

private:
    const SnapshotSource* m_remote = nullptr;
    SnapshotConsumers m_consumers;
    QList<p3::NoteSummary> m_catalog;
    QList<p3::Note> m_notes;
    p3::LinkGraph m_graph;
    bool m_current = false;
};
