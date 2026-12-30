#include "format_utils.h"

#include <QLocale>

namespace windofy {

QString formatDuration(qint64 totalSeconds)
{
    if (totalSeconds < 60) {
        return QStringLiteral("0 min");
    }
    const qint64 totalMinutes = totalSeconds / 60;
    const qint64 days = totalMinutes / (24 * 60);
    const qint64 hours = (totalMinutes % (24 * 60)) / 60;
    const qint64 minutes = totalMinutes % 60;

    if (days > 0) {
        return QStringLiteral("%1 j %2 h").arg(days).arg(hours);
    }
    if (hours > 0) {
        return QStringLiteral("%1 h %2 min").arg(hours).arg(minutes, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1 min").arg(minutes);
}

QString formatBytes(quint64 bytes)
{
    const QStringList units = {QStringLiteral("o"), QStringLiteral("Ko"),
                               QStringLiteral("Mo"), QStringLiteral("Go"),
                               QStringLiteral("To")};
    double value = static_cast<double>(bytes);
    int unit = 0;
    while (value >= 1024.0 && unit < units.size() - 1) {
        value /= 1024.0;
        ++unit;
    }
    if (unit == 0) {
        return QStringLiteral("%1 o").arg(bytes);
    }
    QString number = QLocale(QLocale::French).toString(value, 'f', 1);
    if (number.endsWith(QStringLiteral(",0"))) {
        number.chop(2);
    }
    return QStringLiteral("%1 %2").arg(number, units[unit]);
}

QString formatDateTime(const QDateTime& dateTime)
{
    if (!dateTime.isValid()) {
        return QStringLiteral("Jamais");
    }
    return dateTime.toLocalTime().toString(QStringLiteral("dd/MM/yyyy HH:mm"));
}

QString formatTimeAgo(const QDateTime& dateTime)
{
    if (!dateTime.isValid()) {
        return QStringLiteral("jamais");
    }
    const qint64 seconds = dateTime.secsTo(QDateTime::currentDateTimeUtc());
    if (seconds < 90) {
        return QStringLiteral("à l'instant");
    }
    if (seconds < 3600) {
        return QStringLiteral("il y a %1 min").arg(qMax<qint64>(1, seconds / 60));
    }
    if (seconds < 86400) {
        return QStringLiteral("il y a %1 h").arg(qMax<qint64>(1, seconds / 3600));
    }
    return QStringLiteral("il y a %1 j").arg(qMax<qint64>(1, seconds / 86400));
}

} // namespace windofy
