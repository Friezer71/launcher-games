#pragma once

#include "game_entry.h"

#include <QDateTime>
#include <QFile>
#include <QList>
#include <QString>
#include <QVector>

namespace windofy {

// ---------------------------------------------------------------------------
// Persistance de la bibliothèque dans un fichier JSON local (games.json).
//
// Format du fichier :
// {
//   "version": 1,
//   "games": [ { ...GameEntry... }, ... ]
// }
//
// Sauvegarde atomique via QSaveFile : le fichier n'est jamais corrompu si
// l'application se ferme pendant l'écriture.
// ---------------------------------------------------------------------------
class LibraryStore {
public:
    explicit LibraryStore(QString filePath);

    const QString& filePath() const { return filePath_; }
    const QVector<GameEntry>& games() const { return games_; }
    int count() const { return static_cast<int>(games_.size()); }

    // Charge le fichier. Retourne false si le fichier existe mais est illisible
    // (la bibliothèque reste alors vide, le fichier n'est pas écrasé).
    bool load(QString* errorMessage = nullptr);

    // Sauvegarde atomique. Retourne false en cas d'erreur d'écriture.
    bool save(QString* errorMessage = nullptr) const;

    // Ajoute un jeu (génère l'id et dateAdded si besoin). Retourne l'id,
    // ou une chaîne vide si un jeu avec le même exécutable existe déjà.
    QString add(GameEntry game);

    // Remplace le jeu ayant le même id. Retourne false si introuvable.
    bool update(const GameEntry& game);

    bool removeById(const QString& id);

    GameEntry* findById(const QString& id);
    const GameEntry* findById(const QString& id) const;
    const GameEntry* findByExecutable(const QString& executablePath) const;

    // Met à jour le temps de jeu cumulé et la date de dernier lancement.
    bool addPlayTime(const QString& id, qint64 seconds);
    bool touchPlayed(const QString& id, const QDateTime& when = QDateTime::currentDateTimeUtc());

    // Catégories distinctes triées (pour les filtres et les combos d'édition).
    QStringList categories() const;
    QStringList allTags() const;

private:
    QString filePath_;
    QVector<GameEntry> games_;
};

} // namespace windofy
