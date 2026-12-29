#pragma once

#include <QString>

namespace nexus {

// ---------------------------------------------------------------------------
// Résolution du dossier de données local (games.json + settings.json).
//
// Priorité :
//   1. Variable d'environnement NEXUS_LOCAL_DATA_DIR (tests, usage avancé)
//   2. Mode portable : dossier de l'exécutable, si games.json y existe déjà
//      (ou si aucun dossier applicatif n'est disponible)
//   3. QStandardPaths::AppDataLocation (dossier applicatif par plateforme)
// ---------------------------------------------------------------------------
QString dataDirectory();

// Chemins complets des fichiers de données dans dataDirectory().
QString gamesJsonPath();
QString settingsJsonPath();

} // namespace nexus
