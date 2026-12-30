#include <p3/Sprint3.h>
#include <type_traits>

static_assert(std::is_abstract_v<p3::GraphLayout>);
static_assert(std::is_abstract_v<p3::AttachmentStore>);

int main()
{
    const QString path = QStringLiteral("attachments/0123456789abcdef0123456789abcdef.png");
    for (const auto& suffix : {"png", "jpeg", "jpg", "pdf"}) {
        if (!p3::isAttachmentPath(path.chopped(3) + QString::fromLatin1(suffix))) return 1;
    }
    const QStringList invalid{QString(), QStringLiteral("../") + path,
        QStringLiteral("file:///") + path, path + QStringLiteral("\n"),
        path + QStringLiteral("?v=1"), path + QStringLiteral(".exe"),
        QStringLiteral("attachments/../") + path, QStringLiteral("attachments/short.png")};
    for (const auto& candidate : invalid) {
        if (p3::isAttachmentPath(candidate)) return 2;
    }
    const p3::NoteId id = QStringLiteral("Qt");
    const p3::NodePositions positions{{id, QPointF(0, 0)}};
    return positions.contains(id) && !positions.contains(QStringLiteral("qt")) ? 0 : 3;
}
