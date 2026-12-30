#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace windofy {

// Un exécutable découvert lors d'un scan de dossier.
struct DiscoveredGame {
    QString name;        // Nom déduit du fichier (extension retirée) ou du bundle .app
    QString exePath;     // Chemin complet
    QString workingDir;  // Dossier parent
};

struct ScanOptions {
    QStringList extensions;        // Ex: {".exe", ".bat"} — comparaison insensible à la casse
    bool allowExtensionlessExecutables = false; // Linux/macOS : accepter les binaires sans extension
    bool checkExecutableBit = false; // Linux/macOS : exiger le bit exécutable
    bool includeAppBundles = false;  // macOS : détecter les bundles .app
    bool recursive = true;
    int maxDepth = 8;
    int maxResults = 5000;           // Garde-fou pour les très gros dossiers
    bool skipHidden = true;          // Ignorer .git, .cache, etc.
};

// Extensions pertinentes pour la plateforme courante.
QStringList platformExecutableExtensions();
bool platformCheckExecutableBit();
bool platformIncludeAppBundles();

// Options prêtes à l'emploi pour la plateforme courante.
ScanOptions platformScanOptions(bool recursive = true);

// Parcours récursif (ou plat) d'un dossier à la recherche d'exécutables.
// Les dossiers système/node_modules/.git etc. sont toujours ignorés.
// Le résultat est trié par chemin.
QVector<DiscoveredGame> scanFolder(const QString& rootPath, const ScanOptions& options);

} // namespace windofy
