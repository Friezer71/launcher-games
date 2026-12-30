#include "game_dialog.h"

#include <QCheckBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace windofy {

namespace {

QString executableFileFilter()
{
#if defined(Q_OS_WIN)
    return QStringLiteral("Exécutables (*.exe *.bat *.cmd *.com);;Tous les fichiers (*.*)");
#elif defined(Q_OS_MACOS)
    return QStringLiteral("Applications (*.app);;Exécutables (*);;Tous les fichiers (*)");
#else
    return QStringLiteral("Exécutables et scripts (*)");
#endif
}

// Petit champ texte + bouton « Parcourir... » sur la même ligne.
QWidget* pathRow(QWidget* parent, QLineEdit* edit, const std::function<void()>& onBrowse)
{
    auto* row = new QWidget(parent);
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(edit, 1);
    auto* button = new QPushButton(QStringLiteral("Parcourir..."), row);
    layout->addWidget(button);
    QObject::connect(button, &QPushButton::clicked, row, onBrowse);
    return row;
}

} // namespace

GameDialog::GameDialog(QWidget* parent, const GameEntry* existing, const QStringList& knownCategories)
    : QDialog(parent)
{
    editing_ = existing != nullptr;
    if (existing) {
        original_ = *existing;
    }
    setWindowTitle(editing_ ? tr("Configurer le jeu") : tr("Ajouter un jeu local"));
    setModal(true);
    setMinimumWidth(560);
    buildUi();

    if (existing) {
        nameEdit_->setText(existing->name);
        exeEdit_->setText(existing->executablePath);
        coverEdit_->setText(existing->coverPath);
        workDirEdit_->setText(existing->workingDir);
        argsEdit_->setText(existing->arguments);
        categoryCombo_->setCurrentText(existing->category);
        tagsEdit_->setText(existing->tags.join(QStringLiteral(", ")));
        favoriteCheck_->setChecked(existing->favorite);
    }
    for (const QString& category : knownCategories) {
        if (categoryCombo_->findText(category) < 0) {
            categoryCombo_->addItem(category);
        }
    }
    if (existing && !existing->category.isEmpty()
        && categoryCombo_->findText(existing->category) < 0) {
        categoryCombo_->addItem(existing->category);
        categoryCombo_->setCurrentText(existing->category);
    }
}

void GameDialog::buildUi()
{
    auto* layout = new QVBoxLayout(this);

    auto* form = new QFormLayout();
    form->setLabelAlignment(Qt::AlignRight);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    nameEdit_ = new QLineEdit(this);
    nameEdit_->setPlaceholderText(tr("Ex : Baldur's Gate 3"));
    form->addRow(tr("Nom du jeu"), nameEdit_);

    exeEdit_ = new QLineEdit(this);
    exeEdit_->setPlaceholderText(tr("Chemin complet de l'exécutable"));
#if defined(Q_OS_WIN)
    exeEdit_->setPlaceholderText(tr("Chemin complet (.exe, .bat...)"));
#endif
    form->addRow(tr("Exécutable"), pathRow(this, exeEdit_, [this]() { pickExecutable(); }));

    coverEdit_ = new QLineEdit(this);
    coverEdit_->setPlaceholderText(tr("Optionnel — jaquette (vide = image générée)"));
    form->addRow(tr("Jaquette"), pathRow(this, coverEdit_, [this]() { pickCover(); }));

    workDirEdit_ = new QLineEdit(this);
    workDirEdit_->setPlaceholderText(tr("Vide = dossier de l'exécutable"));
    form->addRow(tr("Dossier de travail"), pathRow(this, workDirEdit_, [this]() { pickWorkingDir(); }));

    argsEdit_ = new QLineEdit(this);
    argsEdit_->setPlaceholderText(tr("Ex : -windowed -dx11  (guillemets acceptés)"));
    form->addRow(tr("Arguments"), argsEdit_);

    categoryCombo_ = new QComboBox(this);
    categoryCombo_->setEditable(true);
    categoryCombo_->setInsertPolicy(QComboBox::InsertAtTop);
    categoryCombo_->lineEdit()->setPlaceholderText(tr("Catégorie (ex : RPG, FPS...)"));
    form->addRow(tr("Catégorie"), categoryCombo_);

    tagsEdit_ = new QLineEdit(this);
    tagsEdit_->setPlaceholderText(tr("Tags séparés par des virgules"));
    form->addRow(tr("Tags"), tagsEdit_);

    favoriteCheck_ = new QCheckBox(tr("Marquer comme favori"), this);
    form->addRow(QString(), favoriteCheck_);

    layout->addLayout(form);

    auto* hint = new QLabel(tr("Astuce : laissez le dossier de travail vide pour utiliser "
                               "automatiquement le dossier de l'exécutable."),
                            this);
    hint->setObjectName(QStringLiteral("MutedLabel"));
    hint->setWordWrap(true);
    layout->addWidget(hint);

    auto* buttons = new QHBoxLayout();
    if (editing_) {
        auto* deleteButton = new QPushButton(tr("Supprimer le jeu"), this);
        deleteButton->setObjectName(QStringLiteral("DangerButton"));
        connect(deleteButton, &QPushButton::clicked, this, [this]() {
            const auto answer = QMessageBox::question(
                this, tr("Supprimer le jeu"),
                tr("Supprimer « %1 » de la bibliothèque ?\n"
                   "Le fichier du jeu sur le disque ne sera pas touché.")
                    .arg(nameEdit_->text().trimmed()),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (answer == QMessageBox::Yes) {
                outcome_ = Outcome::Delete;
                accept();
            }
        });
        buttons->addWidget(deleteButton);
    }
    buttons->addStretch(1);

    auto* cancelButton = new QPushButton(tr("Annuler"), this);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    buttons->addWidget(cancelButton);

    auto* saveButton = new QPushButton(editing_ ? tr("Enregistrer") : tr("Ajouter le jeu"), this);
    saveButton->setObjectName(QStringLiteral("PrimaryButton"));
    saveButton->setDefault(true);
    connect(saveButton, &QPushButton::clicked, this, [this]() {
        if (validate()) {
            outcome_ = Outcome::Save;
            accept();
        }
    });
    buttons->addWidget(saveButton);
    layout->addLayout(buttons);
}

void GameDialog::pickExecutable()
{
    const QString start = exeEdit_->text().trimmed().isEmpty()
        ? QDir::homePath()
        : QFileInfo(exeEdit_->text().trimmed()).absolutePath();
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Choisir l'exécutable du jeu"), start, executableFileFilter());
    if (path.isEmpty()) {
        return;
    }
    exeEdit_->setText(path);
    if (nameEdit_->text().trimmed().isEmpty()) {
        nameEdit_->setText(QFileInfo(path).completeBaseName());
    }
    if (workDirEdit_->text().trimmed().isEmpty()) {
        workDirEdit_->setText(QFileInfo(path).absolutePath());
    }
}

void GameDialog::pickCover()
{
    const QString start = coverEdit_->text().trimmed().isEmpty()
        ? QFileInfo(exeEdit_->text().trimmed()).absolutePath()
        : coverEdit_->text().trimmed();
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Choisir une jaquette"), start,
        tr("Images (*.png *.jpg *.jpeg *.webp *.bmp);;Tous les fichiers (*)"));
    if (!path.isEmpty()) {
        coverEdit_->setText(path);
    }
}

void GameDialog::pickWorkingDir()
{
    const QString start = workDirEdit_->text().trimmed().isEmpty()
        ? QFileInfo(exeEdit_->text().trimmed()).absolutePath()
        : workDirEdit_->text().trimmed();
    const QString path = QFileDialog::getExistingDirectory(
        this, tr("Choisir le dossier de travail"), start);
    if (!path.isEmpty()) {
        workDirEdit_->setText(path);
    }
}

bool GameDialog::validate()
{
    if (nameEdit_->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("Nom manquant"), tr("Donnez un nom à ce jeu."));
        nameEdit_->setFocus();
        return false;
    }
    if (exeEdit_->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("Exécutable manquant"),
                             tr("Choisissez le fichier exécutable du jeu."));
        exeEdit_->setFocus();
        return false;
    }
    return true;
}

GameEntry GameDialog::resultEntry() const
{
    GameEntry entry = original_; // Préserve id, temps de jeu, dates en édition.
    entry.name = nameEdit_->text().trimmed();
    entry.executablePath = exeEdit_->text().trimmed();
    entry.coverPath = coverEdit_->text().trimmed();
    entry.workingDir = workDirEdit_->text().trimmed();
    entry.arguments = argsEdit_->text().trimmed();
    entry.category = categoryCombo_->currentText().trimmed();

    const QStringList rawTags = tagsEdit_->text().split(QLatin1Char(','), Qt::SkipEmptyParts);
    QStringList tags;
    for (const QString& tag : rawTags) {
        const QString clean = tag.trimmed();
        if (!clean.isEmpty() && !tags.contains(clean, Qt::CaseInsensitive)) {
            tags.append(clean);
        }
    }
    entry.tags = tags;
    entry.favorite = favoriteCheck_->isChecked();
    return entry;
}

} // namespace windofy
