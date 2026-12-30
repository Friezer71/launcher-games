#include "scan_dialog.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QListWidgetItem>
#include <QPushButton>
#include <QVBoxLayout>

namespace windofy {

ScanDialog::ScanDialog(QVector<DiscoveredGame> discovered, QWidget* parent)
    : QDialog(parent)
    , discovered_(std::move(discovered))
{
    setWindowTitle(tr("Exécutables découverts"));
    setModal(true);
    resize(640, 420);

    auto* layout = new QVBoxLayout(this);

    auto* intro = new QLabel(
        tr("Cochez les jeux à ajouter à votre bibliothèque locale."));
    intro->setObjectName(QStringLiteral("MutedLabel"));
    intro->setWordWrap(true);
    layout->addWidget(intro);

    list_ = new QListWidget(this);
    for (const DiscoveredGame& game : discovered_) {
        auto* item = new QListWidgetItem(
            QStringLiteral("%1\n    %2").arg(game.name, game.exePath), list_);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Checked);
        item->setToolTip(game.exePath);
    }
    layout->addWidget(list_, 1);
    connect(list_, &QListWidget::itemChanged, this, [this](QListWidgetItem*) {
        updateCountLabel();
    });

    countLabel_ = new QLabel(this);
    layout->addWidget(countLabel_);

    auto* row = new QHBoxLayout();
    auto* allButton = new QPushButton(tr("Tout cocher"), this);
    connect(allButton, &QPushButton::clicked, this, [this]() { setAllChecked(true); });
    row->addWidget(allButton);
    auto* noneButton = new QPushButton(tr("Tout décocher"), this);
    connect(noneButton, &QPushButton::clicked, this, [this]() { setAllChecked(false); });
    row->addWidget(noneButton);
    row->addStretch(1);

    auto* cancelButton = new QPushButton(tr("Annuler"), this);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    row->addWidget(cancelButton);

    auto* addButton = new QPushButton(tr("Ajouter la sélection"), this);
    addButton->setObjectName(QStringLiteral("PrimaryButton"));
    addButton->setDefault(true);
    connect(addButton, &QPushButton::clicked, this, [this]() { accept(); });
    row->addWidget(addButton);
    layout->addLayout(row);

    updateCountLabel();
}

QVector<DiscoveredGame> ScanDialog::selectedGames() const
{
    QVector<DiscoveredGame> result;
    for (int i = 0; i < list_->count() && i < discovered_.size(); ++i) {
        const QListWidgetItem* item = list_->item(i);
        if (item->checkState() == Qt::Checked) {
            result.append(discovered_[i]);
        }
    }
    return result;
}

void ScanDialog::setAllChecked(bool checked)
{
    for (int i = 0; i < list_->count(); ++i) {
        list_->item(i)->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
    }
    updateCountLabel();
}

void ScanDialog::updateCountLabel()
{
    countLabel_->setText(
        tr("%1 jeu(x) sélectionné(s) sur %2 découvert(s)")
            .arg(selectedGames().size(), discovered_.size()));
}

} // namespace windofy
