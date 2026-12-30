#pragma once

#include <QStringList>
#include <QDebug>

namespace p3 {
struct SqlCheck {
    QStringList drivers;
    QString version;
    QString fileResult;
    QString rowResult;
    QString indexResult;
    QString error;
    bool ok() const { return error.isEmpty() && !indexResult.isEmpty(); }
    QString driverText() const;
    QString report() const;
};
inline QString SqlCheck::driverText() const
{
    QString result;
    QDebug stream(&result);
    stream.nospace() << drivers;
    return result;
}

inline QString SqlCheck::report() const
{
    QStringList lines{QStringLiteral("QSqlDatabase::drivers() = ") + driverText()};
    if (!fileResult.isEmpty()) lines << fileResult;
    if (!rowResult.isEmpty()) lines << rowResult;
    if (!indexResult.isEmpty()) lines << indexResult;
    if (!error.isEmpty()) lines << error;
    return lines.join('\n');
}

class SqlProbe {
public:
    virtual ~SqlProbe() = default;
    virtual SqlCheck checkSql(bool current) const = 0;
};
} // namespace p3
