#include "library_store.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QUuid>

#include <algorithm>

namespace windofy {

namespace {
bool samePath(const QString& a, const QString& b)
{
    // Comparaison tolérante aux séparateurs et à la casse (Windows/macOS).
    const QString ca = QFileInfo(a).canonicalFilePath();
    const QString cb = QFileInfo(b).canonicalFilePath();
    const QString pa = ca.isEmpty() ? QFileInfo(a).absoluteFilePath() : ca;
    const QString pb = cb.isEmpty() ? QFileInfo(b).absoluteFilePath() : cb;
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    return pa.compare(pb, Qt::CaseInsensitive) == 0;
#else
    return pa == pb;
#endif
}
} // namespace

LibraryStore::LibraryStore(QString filePath)
    : filePath_(std::move(filePath))
{
}

bool LibraryStore::load(QString* errorMessage)
{
    games_.clear();
    QFile file(filePath_);
    if (!file.exists()) {
        return true; // Première utilisation : bibliothèque vide, pas une erreur.
    }
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Impossible d'ouvrir %1 : %2")
                                .arg(filePath_, file.errorString());
        }
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (doc.isNull() || !doc.isObject()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Fichier corrompu (%1:%2) : %3")
                                .arg(filePath_)
                                .arg(parseError.offset)
                                .arg(parseError.errorString());
        }
        return false;
    }
    const QJsonArray array = doc.object().value(QStringLiteral("games")).toArray();
    for (const QJsonValue& value : array) {
        if (!value.isObject()) {
            continue;
        }
        GameEntry g = GameEntry::fromJson(value.toObject());
        if (g.executablePath.isEmpty()) {
            continue; // Entrée inexploitable, on l'ignore.
        }
        games_.append(g);
    }
    return true;
}

bool LibraryStore::save(QString* errorMessage) const
{
    QJsonArray array;
    for (const GameEntry& g : games_) {
        array.append(g.toJson());
    }
    QJsonObject root;
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("games")] = array;

    QSaveFile file(filePath_);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Impossible d'écrire %1 : %2")
                                .arg(filePath_, file.errorString());
        }
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Échec de la sauvegarde de %1 : %2")
                                .arg(filePath_, file.errorString());
        }
        return false;
    }
    return true;
}

QString LibraryStore::add(GameEntry game)
{
    if (findByExecutable(game.executablePath) != nullptr) {
        return QString(); // Dédoublonnage sur le chemin de l'exécutable.
    }
    if (game.id.isEmpty()) {
        game.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    if (!game.dateAdded.isValid()) {
        game.dateAdded = QDateTime::currentDateTimeUtc();
    }
    games_.append(std::move(game));
    return games_.last().id;
}

bool LibraryStore::update(const GameEntry& game)
{
    for (GameEntry& g : games_) {
        if (g.id == game.id) {
            g = game;
            return true;
        }
    }
    return false;
}

bool LibraryStore::removeById(const QString& id)
{
    for (int i = 0; i < games_.size(); ++i) {
        if (games_[i].id == id) {
            games_.removeAt(i);
            return true;
        }
    }
    return false;
}

GameEntry* LibraryStore::findById(const QString& id)
{
    for (GameEntry& g : games_) {
        if (g.id == id) {
            return &g;
        }
    }
    return nullptr;
}

const GameEntry* LibraryStore::findById(const QString& id) const
{
    for (const GameEntry& g : games_) {
        if (g.id == id) {
            return &g;
        }
    }
    return nullptr;
}

const GameEntry* LibraryStore::findByExecutable(const QString& executablePath) const
{
    if (executablePath.isEmpty()) {
        return nullptr;
    }
    for (const GameEntry& g : games_) {
        if (samePath(g.executablePath, executablePath)) {
            return &g;
        }
    }
    return nullptr;
}

bool LibraryStore::addPlayTime(const QString& id, qint64 seconds)
{
    if (GameEntry* g = findById(id)) {
        g->playTimeSeconds = qMax<qint64>(0, g->playTimeSeconds + seconds);
        return true;
    }
    return false;
}

bool LibraryStore::touchPlayed(const QString& id, const QDateTime& when)
{
    if (GameEntry* g = findById(id)) {
        g->lastPlayed = when;
        return true;
    }
    return false;
}

QStringList LibraryStore::categories() const
{
    QStringList result;
    for (const GameEntry& g : games_) {
        if (!g.category.isEmpty() && !result.contains(g.category)) {
            result.append(g.category);
        }
    }
    result.sort(Qt::CaseInsensitive);
    return result;
}

QStringList LibraryStore::allTags() const
{
    QStringList result;
    for (const GameEntry& g : games_) {
        for (const QString& t : g.tags) {
            if (!result.contains(t)) {
                result.append(t);
            }
        }
    }
    result.sort(Qt::CaseInsensitive);
    return result;
}

} // namespace windofy
