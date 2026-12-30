#pragma once

#include "core/app_settings.h"

#include <QCheckBox>
#include <QDialog>
#include <QLineEdit>
#include <QString>

namespace windofy {

// ---------------------------------------------------------------------------
// Paramètres système : dossiers locaux (défaut, secondaire, captures),
// comportement du scan, accès au dossier de données.
// ---------------------------------------------------------------------------
class SettingsDialog : public QDialog {
public:
    explicit SettingsDialog(const AppSettings& current,
                            const QString& dataDir,
                            QWidget* parent = nullptr);

    AppSettings resultSettings() const;

private:
    void pickFolder(QLineEdit* edit, const QString& title);

    AppSettings original_;
    QLineEdit* defaultFolderEdit_ = nullptr;
    QLineEdit* secondaryFolderEdit_ = nullptr;
    QLineEdit* screenshotsFolderEdit_ = nullptr;
    QCheckBox* recursiveCheck_ = nullptr;
};

} // namespace windofy
