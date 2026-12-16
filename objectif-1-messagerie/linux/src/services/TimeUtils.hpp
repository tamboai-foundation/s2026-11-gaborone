#ifndef TIMEUTILS_HPP
#define TIMEUTILS_HPP

#include <chrono>
#include <string>

#include <QDateTime>
#include <QString>

#include "models.h"

// Conversions between TModeler TimeField values and the millisecond
// timestamps used by the QML layer.
namespace ngoma {

// TModeler's str2time() only keeps the date part, so timestamps are parsed
// here from the stored ISO string ("%Y-%m-%dT%H:%M:%SZ").
inline qint64 toMillis(const TimeField& field)
{
    try {
        const QString value = QString::fromStdString(field.toString());
        if (value.isEmpty()) {
            return 0;
        }
        const QDateTime dateTime = QDateTime::fromString(value, Qt::ISODate);
        if (dateTime.isValid()) {
            return dateTime.toMSecsSinceEpoch();
        }
        return static_cast<qint64>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                field.time().time_since_epoch())
                .count());
    } catch (...) {
        return 0;
    }
}

inline std::chrono::system_clock::time_point now()
{
    return std::chrono::system_clock::now();
}

inline std::chrono::system_clock::time_point minutesAgo(int minutes)
{
    return now() - std::chrono::minutes(minutes);
}

inline std::chrono::system_clock::time_point hoursAgo(int hours)
{
    return now() - std::chrono::hours(hours);
}

inline std::chrono::system_clock::time_point daysAgo(int days)
{
    return now() - std::chrono::hours(24 * days);
}

// Reading a field that holds no value (NULL column loaded from the database)
// makes TModeler's any_cast throw; treat those as empty.
inline QString toQString(const TextField& field)
{
    try {
        return QString::fromStdString(field.get());
    } catch (...) {
        return QString();
    }
}

inline bool toBool(const BoolField& field)
{
    try {
        return field.is();
    } catch (...) {
        return false;
    }
}

template <typename T>
inline int refOf(ModelField<T>& field)
{
    try {
        return field.ref();
    } catch (...) {
        return 0;
    }
}

// TModeler builds SQL statements with raw string literals: an apostrophe would
// break the INSERT/UPDATE. Doubling it is the standard SQL escape.
inline std::string dbText(const QString& value)
{
    QString escaped = value;
    escaped.replace(QLatin1Char('\''), QLatin1String("''"));
    return escaped.toStdString();
}

inline std::string dbText(const std::string& value)
{
    return dbText(QString::fromStdString(value));
}

} // namespace ngoma

#endif // TIMEUTILS_HPP
