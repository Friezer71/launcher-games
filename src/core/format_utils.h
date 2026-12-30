#pragma once

#include <QDateTime>
#include <QString>

namespace windofy {

// "0 min", "45 min", "2 h 05 min", "3 j 4 h"
QString formatDuration(qint64 totalSeconds);

// "512 o", "1,5 Go" (virgule décimale française)
QString formatBytes(quint64 bytes);

// "Jamais" si la date est invalide, sinon "12/06/2026 21:03" (heure locale)
QString formatDateTime(const QDateTime& dateTime);

// "à l'instant", "il y a 12 min", "il y a 3 h", "il y a 5 j" ; "jamais" si invalide
QString formatTimeAgo(const QDateTime& dateTime);

} // namespace windofy
