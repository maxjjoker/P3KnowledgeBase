#include "SavedNoteSnapshot.h"

#include <utility>

SavedNoteSnapshot::SavedNoteSnapshot(SnapshotConsumers consumers)
    : m_consumers(consumers)
{
}

p3::StorageStatus SavedNoteSnapshot::refresh(const p3::NoteStore& store)
{
    m_current = false;
    m_remote = dynamic_cast<const SnapshotSource*>(&store);
    if (m_remote) {
        const auto status = m_remote->fetch(m_catalog, m_notes, m_graph);
        m_current = status.ok();
        return status;
    }
    const auto listed = store.listNotes();
    if (!listed.ok()) {
        return listed.status;
    }
    m_catalog = listed.value;

    QList<p3::Note> pending;
    pending.reserve(m_catalog.size());
    for (const auto& summary : std::as_const(m_catalog)) {
        auto loaded = store.loadListedNote(summary);
        if (!loaded.ok()) {
            return {loaded.status.code,
                    QStringLiteral("读取《%1》失败，%2").arg(summary.id, loaded.status.message)};
        }
        pending.append(std::move(loaded.value));
    }

    // Only a complete collection reaches either consumer. Search can fail, so run it first.
    if (m_consumers.search) {
        const auto status = m_consumers.search->rebuild(pending);
        if (!status.ok()) {
            return {status.code, QStringLiteral("搜索索引重建失败，%1").arg(status.message)};
        }
    }
    if (m_consumers.graph) {
        m_graph = m_consumers.graph->build(pending);
    }
    m_notes = std::move(pending);
    m_current = true;
    return {};
}

p3::StorageResult<QList<p3::SearchHit>> SavedNoteSnapshot::search(const QString& query) const
{
    if (!m_current) {
        return {{}, {p3::StorageError::ReadFailed, QStringLiteral("笔记数据未更新，请点击状态栏中的重试。")}};
    }
    if (m_remote) return m_remote->query(query);
    if (!m_consumers.search) {
        return {{}, {p3::StorageError::ReadFailed, QStringLiteral("全文搜索服务待接入。")}};
    }
    return m_consumers.search->search(query);
}
