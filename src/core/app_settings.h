#pragma once

#include <QString>

namespace windofy {

// ---------------------------------------------------------------------------
// Réglages globaux de l'application, stockés dans settings.json à côté
// de games.json (100 % local, aucun registre système).
// ---------------------------------------------------------------------------
struct AppSettings {
    QString defaultScanFolder;   // Dossier proposé par défaut au scan / à l'ajout
    QString secondaryFolder;     // Dossier secondaire (ex: bibliothèque Steam)
    QString screenshotsFolder;   // Dossier captures d'écran (vide = auto)
    bool recursiveScan = true;   // Scanner les sous-dossiers

    // Charge depuis le fichier JSON. Retourne les valeurs par défaut si
    // le fichier est absent ou illisible.
    static AppSettings load(const QString& filePath);

    // Sauvegarde atomique. Retourne false en cas d'erreur d'écriture.
    bool save(const QString& filePath, QString* errorMessage = nullptr) const;
};

} // namespace windofy
