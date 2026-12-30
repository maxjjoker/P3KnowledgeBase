#pragma once
#include <p3/Sprint3.h>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QElapsedTimer>

namespace wire {
using Obj = QJsonObject;
using Array = QJsonArray;
constexpr int Version = 1;
constexpr int Limit = 64 * 1024 * 1024;
inline QByteArray frame(const Obj& o)
{
    return QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n';
}
inline Obj note(const p3::Note& n)
{
    return {{"id", n.id}, {"title", n.title}, {"body", n.markdown}};
}
inline p3::Note readNote(const Obj& o)
{
    return {o["id"].toString(), o["title"].toString(), o["body"].toString()};
}
inline Obj reply(const p3::StorageStatus& status={}, Obj data={})
{
    data["code"] = int(status.code);
    data["message"] = status.message;
    return data;
}
inline Obj error(const QString& text)
{
    return reply({p3::StorageError::ReadFailed, text});
}
} // namespace wire
