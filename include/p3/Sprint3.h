#pragma once

#include <p3/Sprint2.h>
#include <QHash>
#include <QPointF>
#include <QRegularExpression>

namespace p3 {

// Scene centers in Qt scene units, keyed by the original NoteId.
using NodePositions = QHash<NoteId, QPointF>;

class GraphLayout {
public:
    virtual ~GraphLayout() = default;
    [[nodiscard]] virtual NodePositions layout(const LinkGraph& graph) const = 0;
};

// Format v1. This checks the text only. The store must also check containment on disk.
inline bool isAttachmentPath(const QString& relativePath)
{
    static const QRegularExpression pattern(
        QStringLiteral("\\Aattachments/[0-9a-f]{32}\\.(png|jpg|jpeg|pdf)\\z"));
    return pattern.match(relativePath).hasMatch();
}

class AttachmentStore {
public:
    virtual ~AttachmentStore() = default;
    // Returns a library-relative reference after a successful copy.
    [[nodiscard]] virtual StorageResult<QString> importFile(const QString& sourcePath) = 0;
    // Only a verified, existing local file can be returned as an absolute path.
    [[nodiscard]] virtual StorageResult<QString> resolve(const QString& relativePath) const = 0;
};

} // namespace p3
