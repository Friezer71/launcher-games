#include "settings_dialog.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

namespace windofy {

namespace {

QWidget* folderRow(QWidget* parent, QLineEdit* edit, const std::function<void()>& onBrowse)
{
    auto* row = new QWidget(parent);
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(edit, 1);
    auto* button = new QPushButton(QStringLiteral("Choisir..."), row);
    layout->addWidget(button);
    QObject::connect(button, &QPushButton::clicked, row, onBrowse);
    return row;
}

} // namespace

SettingsDialog::SettingsDialog(const AppSettings& current, const QString& dataDir, QWidget* parent)
    : QDialog(parent)
    , original_(current)
{
    setWindowTitle(tr("Paramètres système — Windofy"));
    setModal(true);
    setMinimumWidth(580);

    auto* layout = new QVBoxLayout(this);

    auto* form = new QFormLayout();
    form->setLabelAlignment(Qt::AlignRight);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    defaultFolderEdit_ = new QLineEdit(current.defaultScanFolder, this);
    defaultFolderEdit_->setPlaceholderText(tr("Dossier proposé pour « Scanner un dossier »"));
    form->addRow(tr("Dossier par défaut"),
                 folderRow(this, defaultFolderEdit_,
                           [this]() { pickFolder(defaultFolderEdit_, tr("Dossier par défaut")); }));

    secondaryFolderEdit_ = new QLineEdit(current.secondaryFolder, this);
    secondaryFolderEdit_->setPlaceholderText(tr("Ex : bibliothèque Steam, disque jeux..."));
    form->addRow(tr("Dossier secondaire"),
                 folderRow(this, secondaryFolderEdit_,
                           [this]() { pickFolder(secondaryFolderEdit_, tr("Dossier secondaire")); }));

    screenshotsFolderEdit_ = new QLineEdit(current.screenshotsFolder, this);
    screenshotsFolderEdit_->setPlaceholderText(tr("Vide = dossier Images/Screenshots"));
    form->addRow(tr("Captures d'écran"),
                 folderRow(this, screenshotsFolderEdit_,
                           [this]() { pickFolder(screenshotsFolderEdit_, tr("Dossier captures d'écran")); }));

    recursiveCheck_ = new QCheckBox(tr("Scanner récursivement les sous-dossiers"), this);
    recursiveCheck_->setChecked(current.recursiveScan);
    form->addRow(QString(), recursiveCheck_);
    layout->addLayout(form);

    auto* dataRow = new QHBoxLayout();
    auto* dataLabel = new QLabel(tr("Dossier de données (games.json) : %1").arg(dataDir), this);
    dataLabel->setObjectName(QStringLiteral("MutedLabel"));
    dataLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    dataRow->addWidget(dataLabel, 1);
    auto* openDataButton = new QPushButton(tr("Ouvrir le dossier"), this);
    connect(openDataButton, &QPushButton::clicked, this, [dataDir]() {
        QDesktopServices::openUrl(QUrl::fromLocalFile(dataDir));
    });
    dataRow->addWidget(openDataButton);
    layout->addLayout(dataRow);

    auto* buttons = new QHBoxLayout();
    buttons->addStretch(1);
    auto* cancelButton = new QPushButton(tr("Annuler"), this);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    buttons->addWidget(cancelButton);
    auto* saveButton = new QPushButton(tr("Enregistrer"), this);
    saveButton->setObjectName(QStringLiteral("PrimaryButton"));
    saveButton->setDefault(true);
    connect(saveButton, &QPushButton::clicked, this, [this]() {
        const QStringList folders = {defaultFolderEdit_->text().trimmed(),
                                     secondaryFolderEdit_->text().trimmed(),
                                     screenshotsFolderEdit_->text().trimmed()};
        for (const QString& folder : folders) {
            if (!folder.isEmpty() && !QDir(folder).exists()) {
                if (QMessageBox::question(
                        this, tr("Dossier introuvable"),
                        tr("Le dossier suivant n'existe pas :\n%1\nLe créer ?").arg(folder),
                        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) {
                    QDir().mkpath(folder);
                } else {
                    return;
                }
            }
        }
        accept();
    });
    buttons->addWidget(saveButton);
    layout->addLayout(buttons);
}

AppSettings SettingsDialog::resultSettings() const
{
    AppSettings settings = original_;
    settings.defaultScanFolder = defaultFolderEdit_->text().trimmed();
    settings.secondaryFolder = secondaryFolderEdit_->text().trimmed();
    settings.screenshotsFolder = screenshotsFolderEdit_->text().trimmed();
    settings.recursiveScan = recursiveCheck_->isChecked();
    return settings;
}

void SettingsDialog::pickFolder(QLineEdit* edit, const QString& title)
{
    const QString start = edit->text().trimmed().isEmpty() ? QDir::homePath() : edit->text().trimmed();
    const QString path = QFileDialog::getExistingDirectory(this, title, start);
    if (!path.isEmpty()) {
        edit->setText(path);
    }
}

} // namespace windofy
