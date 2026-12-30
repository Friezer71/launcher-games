#pragma once

#include "game_entry.h"

#include <QVector>

namespace windofy {

struct LibraryStats {
    int gameCount = 0;
    int favoriteCount = 0;
    qint64 totalPlayTimeSeconds = 0;
    quint64 knownExecutablesBytes = 0; // Somme des tailles des exécutables trouvés
    quint64 diskTotalBytes = 0;        // Volume de diskRootPath (0 si indisponible)
    quint64 diskFreeBytes = 0;
};

// Calcule les statistiques globales de la bibliothèque.
// diskRootPath : dossier ou volume dont on veut l'espace total/libre
// (ex: le dossier de données ou le dossier personnel).
LibraryStats computeStats(const QVector<GameEntry>& games, const QString& diskRootPath);

} // namespace windofy
