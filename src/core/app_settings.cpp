#include "app_settings.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace windofy {

AppSettings AppSettings::load(const QString& filePath)
{
    AppSettings settings;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return settings;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        return settings;
    }
    const QJsonObject obj = doc.object();
    settings.defaultScanFolder = obj.value(QStringLiteral("default_folder")).toString();
    settings.secondaryFolder = obj.value(QStringLiteral("secondary_folder")).toString();
    settings.screenshotsFolder = obj.value(QStringLiteral("screenshots_folder")).toString();
    settings.recursiveScan = obj.value(QStringLiteral("recursive_scan")).toBool(true);
    return settings;
}

bool AppSettings::save(const QString& filePath, QString* errorMessage) const
{
    QJsonObject obj;
    obj[QStringLiteral("default_folder")] = defaultScanFolder;
    obj[QStringLiteral("secondary_folder")] = secondaryFolder;
    obj[QStringLiteral("screenshots_folder")] = screenshotsFolder;
    obj[QStringLiteral("recursive_scan")] = recursiveScan;

    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Impossible d'écrire %1 : %2")
                                .arg(filePath, file.errorString());
        }
        return false;
    }
    file.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Échec de la sauvegarde de %1 : %2")
                                .arg(filePath, file.errorString());
        }
        return false;
    }
    return true;
}

} // namespace windofy
