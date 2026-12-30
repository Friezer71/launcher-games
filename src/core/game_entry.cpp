#include "game_entry.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QUuid>

namespace windofy {

bool GameEntry::isExecutableFound() const
{
    return !executablePath.isEmpty() && QFileInfo::exists(executablePath);
}

QJsonObject GameEntry::toJson() const
{
    QJsonObject obj;
    obj[QStringLiteral("id")] = id;
    obj[QStringLiteral("name")] = name;
    obj[QStringLiteral("executable")] = executablePath;
    obj[QStringLiteral("working_dir")] = workingDir;
    obj[QStringLiteral("arguments")] = arguments;
    obj[QStringLiteral("cover")] = coverPath;
    obj[QStringLiteral("category")] = category;

    QJsonArray tagsJson;
    for (const QString& tag : tags) {
        tagsJson.append(tag);
    }
    obj[QStringLiteral("tags")] = tagsJson;

    obj[QStringLiteral("favorite")] = favorite;
    obj[QStringLiteral("play_time_seconds")] = playTimeSeconds;
    obj[QStringLiteral("last_played")] =
        lastPlayed.isValid() ? lastPlayed.toUTC().toString(Qt::ISODate) : QString();
    obj[QStringLiteral("date_added")] =
        dateAdded.isValid() ? dateAdded.toUTC().toString(Qt::ISODate) : QString();
    return obj;
}

GameEntry GameEntry::fromJson(const QJsonObject& json)
{
    GameEntry g;
    g.id = json.value(QStringLiteral("id")).toString();
    if (g.id.isEmpty()) {
        g.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    g.name = json.value(QStringLiteral("name")).toString();
    g.executablePath = json.value(QStringLiteral("executable")).toString();
    g.workingDir = json.value(QStringLiteral("working_dir")).toString();
    g.arguments = json.value(QStringLiteral("arguments")).toString();
    g.coverPath = json.value(QStringLiteral("cover")).toString();
    g.category = json.value(QStringLiteral("category")).toString();

    const QJsonArray tagsJson = json.value(QStringLiteral("tags")).toArray();
    for (const QJsonValue& v : tagsJson) {
        g.tags.append(v.toString());
    }

    g.favorite = json.value(QStringLiteral("favorite")).toBool(false);
    g.playTimeSeconds = json.value(QStringLiteral("play_time_seconds")).toVariant().toLongLong();
    g.lastPlayed = QDateTime::fromString(
        json.value(QStringLiteral("last_played")).toString(), Qt::ISODate);
    g.dateAdded = QDateTime::fromString(
        json.value(QStringLiteral("date_added")).toString(), Qt::ISODate);
    if (!g.dateAdded.isValid()) {
        g.dateAdded = QDateTime::currentDateTimeUtc();
    }
    if (g.name.isEmpty() && !g.executablePath.isEmpty()) {
        g.name = QFileInfo(g.executablePath).completeBaseName();
    }
    return g;
}

} // namespace windofy
