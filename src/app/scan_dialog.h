#pragma once

#include "core/folder_scanner.h"

#include <QDialog>
#include <QListWidget>
#include <QVector>

class QLabel;

namespace windofy {

// ---------------------------------------------------------------------------
// Résultats d'un scan de dossier : liste à cocher des exécutables découverts
// (déjà filtrés : ceux présents dans la bibliothèque sont exclus en amont).
// ---------------------------------------------------------------------------
class ScanDialog : public QDialog {
public:
    explicit ScanDialog(QVector<DiscoveredGame> discovered, QWidget* parent = nullptr);

    // Jeux cochés par l'utilisateur.
    QVector<DiscoveredGame> selectedGames() const;

private:
    void setAllChecked(bool checked);
    void updateCountLabel();

    QVector<DiscoveredGame> discovered_;
    QListWidget* list_ = nullptr;
    QLabel* countLabel_ = nullptr;
};

} // namespace windofy
