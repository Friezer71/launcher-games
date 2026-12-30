#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace windofy {

// ---------------------------------------------------------------------------
// Une entrée de la bibliothèque locale.
// Toutes les données sont stockées dans games.json (voir LibraryStore).
// ---------------------------------------------------------------------------
struct GameEntry {
    QString id;             // QUuid sans accolades, généré à la création
    QString name;           // Nom affiché
    QString executablePath; // Chemin complet de l'exécutable (.exe, binaire, .bat...)
    QString workingDir;     // Répertoire de travail (vide = dossier de l'exécutable)
    QString arguments;      // Arguments de lancement (ligne de commande, quotes gérées)
    QString coverPath;      // Chemin de l'image/jaquette (vide = générée automatiquement)
    QString category;       // Catégorie principale (ex: "RPG", "FPS")
    QStringList tags;       // Tags libres
    bool favorite = false;
    qint64 playTimeSeconds = 0; // Temps de jeu cumulé
    QDateTime lastPlayed;       // Invalid si jamais lancé
    QDateTime dateAdded;

    bool isExecutableFound() const;

    QJsonObject toJson() const;
    static GameEntry fromJson(const QJsonObject& json);
};

} // namespace windofy
