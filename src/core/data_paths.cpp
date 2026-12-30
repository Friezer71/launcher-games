#include "data_paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace windofy {

QString dataDirectory()
{
    QString env = qEnvironmentVariable("WINDOFY_DATA_DIR");
    if (env.isEmpty()) {
        // Ancien nom (avant le renommage en Windofy) : compatibilité.
        env = qEnvironmentVariable("NEXUS_LOCAL_DATA_DIR");
    }
    if (!env.isEmpty()) {
        QDir().mkpath(env);
        return env;
    }

    const QString appDir = QCoreApplication::applicationDirPath();
    const QString portableFile = QDir(appDir).filePath(QStringLiteral("games.json"));
    if (QFileInfo::exists(portableFile)) {
        return appDir; // Mode portable : la bibliothèque vit à côté du .exe/binaire.
    }

    QString standard = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (standard.isEmpty()) {
        standard = appDir;
    }
    QDir().mkpath(standard);
    return standard;
}

QString gamesJsonPath()
{
    return QDir(dataDirectory()).filePath(QStringLiteral("games.json"));
}

QString settingsJsonPath()
{
    return QDir(dataDirectory()).filePath(QStringLiteral("settings.json"));
}

} // namespace windofy
