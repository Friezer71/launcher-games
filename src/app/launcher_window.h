#pragma once

#include "core/app_settings.h"
#include "core/game_entry.h"
#include "core/library_store.h"
#include "core/process_launcher.h"

#include <QButtonGroup>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMap>
#include <QPixmap>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QVector>

class QProgressBar;
class QScrollArea;

namespace nexus {

// ---------------------------------------------------------------------------
// Fenêtre principale de NEXUS LOCAL — 4 zones :
//   1. barre latérale gauche (logo, navigation, statistiques locales)
//   2. barre supérieure (recherche, ajout, scan, paramètres)
//   3. zone centrale (hero du jeu sélectionné + grille de cartes)
//   4. panneau latéral droit (dossiers, activité récente, raccourcis)
// + barre de statut en bas.
//
// Aucune classe n'utilise Q_OBJECT : les connexions passent par des lambdas
// et un polling QTimer, ce qui garde le binaire simple et le démarrage rapide.
// ---------------------------------------------------------------------------
class LauncherWindow : public QMainWindow {
public:
    // gamesPath / settingsPath explicites (tests, mode portable).
    explicit LauncherWindow(QString gamesPath,
                            QString settingsPath,
                            QWidget* parent = nullptr);
    ~LauncherWindow() override;

    const LibraryStore& store() const { return store_; }
    QString selectedId() const { return selectedId_; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    enum class View { Library, Favorites, Categories, Recent };

    struct CardWidgets {
        QLabel* badge = nullptr;
        QPushButton* launchButton = nullptr;
        QLabel* coverLabel = nullptr;
        QPixmap normalCover;
        QPixmap zoomCover;
        bool coverZoomed = false; // Jaquette zoomée au survol (swap sans timer)
    };

    // Construction de l'interface
    void buildUi();
    QWidget* buildSidebar();
    QWidget* buildTopBar();
    QWidget* buildHero();
    QWidget* buildGridArea();
    QWidget* buildRightPanel();
    void buildStatusBar();

    // Logique d'affichage
    QVector<const GameEntry*> visibleGames() const;
    void rebuildAll();
    void rebuildGrid();
    void refreshHero();
    void refreshStats();
    void refreshRecent();
    void refreshChips();
    void refreshStatusBar();
    void refreshDynamicStates(); // badges + statut, toutes les secondes
    void applyView(View view);
    void selectGame(const QString& id);

    // Actions
    void launchGame(const QString& id);
    void toggleFavorite(const QString& id);
    void openGameFolder(const GameEntry& entry);
    void showAddDialog();
    void showConfigureDialog();
    void showScanDialog();
    void showSettingsDialog();
    void chooseFolder(int which); // 0 = défaut, 1 = secondaire
    bool saveStore(bool warnUser = true);
    bool saveSettings();

    LibraryStore store_;
    QString settingsPath_;
    AppSettings settings_;
    ProcessLauncher launcher_;

    View view_ = View::Library;
    QString searchText_;
    QString activeCategory_;
    bool activeIsTag_ = false;
    QString selectedId_;

    // Barre latérale
    QButtonGroup* navGroup_ = nullptr;
    QPushButton* navLibraryButton_ = nullptr;
    QPushButton* navFavoritesButton_ = nullptr;
    QPushButton* navCategoriesButton_ = nullptr;
    QPushButton* navRecentButton_ = nullptr;
    QLabel* statGamesLabel_ = nullptr;
    QLabel* statTimeLabel_ = nullptr;
    QLabel* statDiskLabel_ = nullptr;

    // Barre supérieure
    QLineEdit* searchEdit_ = nullptr;

    // Zone centrale
    QLabel* heroCover_ = nullptr;
    QLabel* heroTitle_ = nullptr;
    QLabel* heroBadgeExe_ = nullptr;
    QLabel* heroExeLabel_ = nullptr;
    QLabel* heroArgsLabel_ = nullptr;
    QLabel* heroMetaLabel_ = nullptr;
    QLabel* heroStatusLabel_ = nullptr;
    QPushButton* heroLaunchButton_ = nullptr;
    QPushButton* heroFolderButton_ = nullptr;
    QPushButton* heroConfigButton_ = nullptr;
    QPushButton* heroFavoriteButton_ = nullptr;
    QWidget* chipBar_ = nullptr;
    QHBoxLayout* chipLayout_ = nullptr;
    QWidget* gridContainer_ = nullptr;
    QGridLayout* gridLayout_ = nullptr;
    QMap<QString, CardWidgets> cardWidgets_;

    // Panneau droit (masqué par défaut : interface épurée)
    QWidget* rightPanel_ = nullptr;
    QLabel* defaultFolderLabel_ = nullptr;
    QLabel* secondaryFolderLabel_ = nullptr;
    QListWidget* recentList_ = nullptr;

    // Barre de statut
    QLabel* statusGamesLabel_ = nullptr;
    QProgressBar* busyBar_ = nullptr; // Visible uniquement quand un jeu tourne
    QLabel* statusRunningLabel_ = nullptr;

    // Animations ponctuelles (aucun rendu continu au repos)
    QString heroAnimatedForId_;
    QPixmap heroNormalCover_;
    QPixmap heroZoomCover_;
    bool heroCoverZoomed_ = false;

    QTimer uiTimer_;
};

} // namespace nexus
