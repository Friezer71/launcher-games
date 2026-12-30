#pragma once

#include "core/game_entry.h"

#include <QComboBox>
#include <QDialog>
#include <QLineEdit>

class QCheckBox;
class QPushButton;

namespace windofy {

// ---------------------------------------------------------------------------
// Dialogue d'ajout / d'édition d'un jeu.
// Sélecteurs de fichiers natifs (QFileDialog) pour l'exécutable et la
// jaquette, édition des arguments et du répertoire de travail.
// Le bouton « Supprimer » n'apparaît qu'en édition.
// ---------------------------------------------------------------------------
class GameDialog : public QDialog {
public:
    enum class Outcome { Cancelled, Save, Delete };

    explicit GameDialog(QWidget* parent = nullptr,
                        const GameEntry* existing = nullptr,
                        const QStringList& knownCategories = {});

    Outcome outcome() const { return outcome_; }
    GameEntry resultEntry() const;

private:
    void buildUi();
    void pickExecutable();
    void pickCover();
    void pickWorkingDir();
    bool validate();

    GameEntry original_;
    bool editing_ = false;
    Outcome outcome_ = Outcome::Cancelled;

    QLineEdit* nameEdit_ = nullptr;
    QLineEdit* exeEdit_ = nullptr;
    QLineEdit* coverEdit_ = nullptr;
    QLineEdit* workDirEdit_ = nullptr;
    QLineEdit* argsEdit_ = nullptr;
    QComboBox* categoryCombo_ = nullptr;
    QLineEdit* tagsEdit_ = nullptr;
    QCheckBox* favoriteCheck_ = nullptr;
};

} // namespace windofy
