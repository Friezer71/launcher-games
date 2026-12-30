#include "launcher_window.h"

#include "core/folder_scanner.h"
#include "core/format_utils.h"
#include "core/library_stats.h"
#include "game_dialog.h"
#include "scan_dialog.h"
#include "settings_dialog.h"

#include <QApplication>
#include <QCursor>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontMetrics>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPixmapCache>
#include <QProcess>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QScrollArea>
#include <QStandardPaths>
#include <QStatusBar>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

namespace nexus {

namespace {

constexpr int kGridColumns = 3;

// --- Jaquettes -------------------------------------------------------------

QPixmap roundedPixmap(const QPixmap& source, int width, int height)
{
    if (source.isNull()) {
        return source;
    }
    QPixmap scaled = source.scaled(width, height, Qt::KeepAspectRatioByExpanding,
                                   Qt::SmoothTransformation);
    const int x = qMax(0, (scaled.width() - width) / 2);
    const int y = qMax(0, (scaled.height() - height) / 2);
    scaled = scaled.copy(x, y, width, height);

    QPixmap result(width, height);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setRenderHint(QPainter::Antialiasing);
    QPainterPath path;
    path.addRoundedRect(QRectF(0, 0, width, height), 12, 12);
    painter.setClipPath(path);
    painter.drawPixmap(0, 0, scaled);
    return result;
}

QString initialsOf(const QString& name)
{
    QString initials;
    const QStringList words = name.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString& word : words) {
        if (!word.isEmpty()) {
            initials.append(word.at(0).toUpper());
        }
        if (initials.size() >= 2) {
            break;
        }
    }
    return initials.isEmpty() ? QStringLiteral("?") : initials;
}

// Jaquette générée localement quand l'utilisateur n'en a pas choisi :
// dégradé déterministe (d'après le nom) + initiales. Aucun réseau.
QPixmap generatedCover(const GameEntry& game, int width, int height)
{
    const size_t hash = qHash(game.name + game.executablePath);
    const int hue = static_cast<int>(hash % 360);
    QPixmap pixmap(width, height);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    QLinearGradient gradient(0, 0, width, height);
    gradient.setColorAt(0, QColor::fromHsv(hue, 55, 42));
    gradient.setColorAt(1, QColor::fromHsv((hue + 45) % 360, 65, 24));
    painter.fillRect(pixmap.rect(), gradient);

    // Halo décoratif.
    painter.setBrush(QColor(255, 255, 255, 22));
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(QPoint(width - 20, 10), 90, 60);

    QFont font = painter.font();
    font.setPointSize(34);
    font.setBold(true);
    painter.setFont(font);
    painter.setPen(QColor(255, 255, 255, 235));
    painter.drawText(pixmap.rect(), Qt::AlignCenter, initialsOf(game.name));

    QPainterPath clip;
    clip.addRoundedRect(QRectF(0, 0, width, height), 12, 12);
    painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
    painter.setClipPath(clip);
    painter.fillRect(pixmap.rect(), Qt::black);
    return pixmap;
}

// Image source (non arrondie) : vraie jaquette recadrée, sinon générée.
QPixmap rawCoverPixmap(const GameEntry& game, int width, int height)
{
    if (!game.coverPath.isEmpty()) {
        QPixmap cover(game.coverPath);
        if (!cover.isNull()) {
            QPixmap scaled = cover.scaled(width, height, Qt::KeepAspectRatioByExpanding,
                                          Qt::SmoothTransformation);
            const int x = qMax(0, (scaled.width() - width) / 2);
            const int y = qMax(0, (scaled.height() - height) / 2);
            return scaled.copy(x, y, width, height);
        }
    }
    return generatedCover(game, width, height);
}

// Jaquette arrondie, mise en cache (QPixmapCache) : les reconstructions de
// grille (recherche, filtres) ne re-décodent plus les images à chaque fois.
// Variante « zoom » pour le survol : même sortie, source 14 % plus grande
// recadrée au centre — zoom optique sans aucun timer ni rendu continu.
QPixmap coverPixmap(const GameEntry& game, int width, int height, bool zoomed = false)
{
    const int effectiveWidth = zoomed ? qRound(width * 1.14) : width;
    const int effectiveHeight = zoomed ? qRound(height * 1.14) : height;

    const QFileInfo coverInfo(game.coverPath);
    const QString identity = game.coverPath.isEmpty()
        ? game.name + QLatin1Char('|') + game.executablePath
        : game.coverPath;
    const QString key = QStringLiteral("nexus-cover|%1|%2|%3x%4|%5")
                            .arg(identity)
                            .arg(coverInfo.lastModified().toMSecsSinceEpoch())
                            .arg(effectiveWidth)
                            .arg(effectiveHeight)
                            .arg(zoomed ? 1 : 0);

    QPixmap cached;
    if (QPixmapCache::find(key, &cached)) {
        return cached;
    }

    QPixmap result = roundedPixmap(rawCoverPixmap(game, effectiveWidth, effectiveHeight),
                                   width, height);
    QPixmapCache::insert(key, result);
    return result;
}

// Fondu ponctuel d'un widget (apparition de carte, changement de sélection,
// démarrage). L'effet est retiré à la fin : au repos, aucun coût permanent.
void animateOpacity(QWidget* widget, double fromOpacity, int durationMs)
{
    if (widget == nullptr) {
        return;
    }
    auto* effect = new QGraphicsOpacityEffect(widget);
    effect->setOpacity(fromOpacity);
    widget->setGraphicsEffect(effect);

    auto* animation = new QPropertyAnimation(effect, "opacity", widget);
    animation->setDuration(durationMs);
    animation->setStartValue(fromOpacity);
    animation->setEndValue(1.0);
    // setGraphicsEffect(nullptr) détruit l'effet : ne pas y toucher ensuite.
    QObject::connect(animation, &QPropertyAnimation::finished, effect,
                     [widget]() { widget->setGraphicsEffect(nullptr); });
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

const char* badgeStyleSheet(bool running)
{
    // Style inline : l'état change dynamiquement (Prêt / En cours...).
    return running
        ? "background:#155e75;color:#a5f3fc;border:1px solid #22d3ee;"
          "border-radius:8px;padding:2px 8px;font-size:10px;font-weight:700;"
        : "background:#064e3b;color:#6ee7b7;border:1px solid #059669;"
          "border-radius:8px;padding:2px 8px;font-size:10px;font-weight:700;";
}

void installCardEventFilter(QWidget* widget, QObject* filter)
{
    widget->installEventFilter(filter);
    const auto children = widget->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
    for (QWidget* child : children) {
        installCardEventFilter(child, filter);
    }
}

void clearLayout(QLayout* layout)
{
    while (QLayoutItem* item = layout->takeAt(0)) {
        if (QWidget* widget = item->widget()) {
            delete widget;
        } else if (item->layout()) {
            clearLayout(item->layout());
            delete item->layout();
        }
        delete item;
    }
}

bool openTaskManager()
{
#if defined(Q_OS_WIN)
    return QProcess::startDetached(QStringLiteral("taskmgr.exe"));
#elif defined(Q_OS_MACOS)
    return QProcess::startDetached(QStringLiteral("/usr/bin/open"),
                                   {QStringLiteral("-a"), QStringLiteral("Activity Monitor")});
#else
    const QStringList candidates = {QStringLiteral("gnome-system-monitor"),
                                    QStringLiteral("ksysguard"),
                                    QStringLiteral("xfce4-taskmanager"),
                                    QStringLiteral("mate-system-monitor"),
                                    QStringLiteral("lxqt-taskmanager")};
    for (const QString& candidate : candidates) {
        const QString path = QStandardPaths::findExecutable(candidate);
        if (!path.isEmpty()) {
            return QProcess::startDetached(path);
        }
    }
    const QString htop = QStandardPaths::findExecutable(QStringLiteral("htop"));
    const QString terminal = QStandardPaths::findExecutable(QStringLiteral("xterm"));
    if (!htop.isEmpty() && !terminal.isEmpty()) {
        return QProcess::startDetached(terminal, {QStringLiteral("-e"), htop});
    }
    return false;
#endif
}

} // namespace

// --- Construction ----------------------------------------------------------

LauncherWindow::LauncherWindow(QString gamesPath, QString settingsPath, QWidget* parent)
    : QMainWindow(parent)
    , store_(std::move(gamesPath))
    , settingsPath_(std::move(settingsPath))
{
    setWindowTitle(tr("NEXUS LOCAL — Bibliothèque locale"));
    setMinimumSize(1150, 680);
    resize(1520, 920);

    settings_ = AppSettings::load(settingsPath_);

    launcher_.onFinished = [this](const QString& gameId, qint64 elapsedSeconds) {
        QString name = gameId;
        if (const GameEntry* game = store_.findById(gameId)) {
            name = game->name;
            store_.addPlayTime(gameId, elapsedSeconds);
        }
        saveStore(false);
        statusBar()->showMessage(
            tr("%1 terminé — session de %2 comptabilisée.").arg(name, formatDuration(elapsedSeconds)),
            6000);
        rebuildAll();
    };
    launcher_.onStarted = [this](const QString&) { refreshDynamicStates(); };

    QString error;
    if (!store_.load(&error)) {
        QTimer::singleShot(0, this, [this, error]() {
            QMessageBox::warning(this, tr("Bibliothèque illisible"),
                                 tr("%1\n\nUne nouvelle bibliothèque sera créée à la "
                                    "prochaine sauvegarde.").arg(error));
        });
    }

    buildUi();
    rebuildAll();

    // Court fondu d'ouverture (260 ms, une seule fois au démarrage).
    animateOpacity(centralWidget(), 0.0, 260);

    connect(&uiTimer_, &QTimer::timeout, this, [this]() { refreshDynamicStates(); });
    uiTimer_.start(1000);
}

LauncherWindow::~LauncherWindow() = default;

void LauncherWindow::buildUi()
{
    auto* central = new QWidget(this);
    central->setObjectName(QStringLiteral("CentralWidget"));
    auto* root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    root->addWidget(buildSidebar());

    auto* centerColumn = new QWidget(central);
    centerColumn->setObjectName(QStringLiteral("CenterColumn"));
    auto* centerLayout = new QVBoxLayout(centerColumn);
    centerLayout->setContentsMargins(0, 0, 0, 0);
    centerLayout->setSpacing(12);
    centerLayout->addWidget(buildTopBar());
    centerLayout->addWidget(buildHero());
    centerLayout->addWidget(buildGridArea(), 1);
    root->addWidget(centerColumn, 1);

    rightPanel_ = buildRightPanel();
    rightPanel_->setVisible(false); // Épuré par défaut (bouton ☰ en haut)
    root->addWidget(rightPanel_);
    setCentralWidget(central);
    buildStatusBar();
}

QWidget* LauncherWindow::buildSidebar()
{
    auto* sidebar = new QWidget(this);
    sidebar->setObjectName(QStringLiteral("Sidebar"));
    sidebar->setFixedWidth(248);
    auto* layout = new QVBoxLayout(sidebar);
    layout->setContentsMargins(16, 18, 16, 16);
    layout->setSpacing(8);

    auto* logoRow = new QHBoxLayout();
    auto* logoMark = new QLabel(QStringLiteral("N"), sidebar);
    logoMark->setObjectName(QStringLiteral("LogoMark"));
    logoMark->setFixedSize(38, 38);
    logoMark->setAlignment(Qt::AlignCenter);
    logoRow->addWidget(logoMark);
    auto* logoTexts = new QVBoxLayout();
    logoTexts->setSpacing(0);
    auto* logoTitle = new QLabel(QStringLiteral("NEXUS LOCAL"), sidebar);
    logoTitle->setObjectName(QStringLiteral("LogoTitle"));
    logoTexts->addWidget(logoTitle);
    logoRow->addLayout(logoTexts, 1);
    layout->addLayout(logoRow);

    auto* separator = new QFrame(sidebar);
    separator->setFrameShape(QFrame::HLine);
    separator->setObjectName(QStringLiteral("Separator"));
    layout->addWidget(separator);

    auto* navCaption = new QLabel(tr("NAVIGATION"), sidebar);
    navCaption->setObjectName(QStringLiteral("CaptionLabel"));
    layout->addWidget(navCaption);

    navGroup_ = new QButtonGroup(this);
    navGroup_->setExclusive(true);
    auto makeNavButton = [this, layout](const QString& text, View view, bool checked) {
        auto* button = new QPushButton(text, this);
        button->setObjectName(QStringLiteral("NavButton"));
        button->setCheckable(true);
        button->setChecked(checked);
        button->setMinimumHeight(38);
        button->setCursor(Qt::PointingHandCursor);
        navGroup_->addButton(button, static_cast<int>(view));
        connect(button, &QPushButton::clicked, this, [this, view]() { applyView(view); });
        layout->addWidget(button);
        return button;
    };
    navLibraryButton_ = makeNavButton(tr("Ma Bibliothèque"), View::Library, true);
    navFavoritesButton_ = makeNavButton(tr("Favoris"), View::Favorites, false);
    navCategoriesButton_ = makeNavButton(tr("Catégories / Tags"), View::Categories, false);
    navRecentButton_ = makeNavButton(tr("Récents"), View::Recent, false);

    auto* settingsNavButton = new QPushButton(tr("Paramètres système"), this);
    settingsNavButton->setObjectName(QStringLiteral("NavButton"));
    settingsNavButton->setMinimumHeight(38);
    settingsNavButton->setCursor(Qt::PointingHandCursor);
    connect(settingsNavButton, &QPushButton::clicked, this, [this]() { showSettingsDialog(); });
    layout->addWidget(settingsNavButton);

    layout->addStretch(1);

    auto* statsCard = new QFrame(sidebar);
    statsCard->setObjectName(QStringLiteral("StatsCard"));
    auto* statsLayout = new QVBoxLayout(statsCard);
    statsLayout->setContentsMargins(12, 12, 12, 12);
    statsLayout->setSpacing(4);
    auto* statsTitle = new QLabel(tr("Statistiques locales"), statsCard);
    statsTitle->setObjectName(QStringLiteral("SectionTitle"));
    statsLayout->addWidget(statsTitle);
    statGamesLabel_ = new QLabel(statsCard);
    statGamesLabel_->setObjectName(QStringLiteral("StatLine"));
    statGamesLabel_->setWordWrap(true);
    statTimeLabel_ = new QLabel(statsCard);
    statTimeLabel_->setObjectName(QStringLiteral("StatLine"));
    statTimeLabel_->setWordWrap(true);
    statDiskLabel_ = new QLabel(statsCard);
    statDiskLabel_->setObjectName(QStringLiteral("StatLine"));
    statDiskLabel_->setWordWrap(true);
    statsLayout->addWidget(statGamesLabel_);
    statsLayout->addWidget(statTimeLabel_);
    statsLayout->addWidget(statDiskLabel_);
    auto* manageFoldersButton = new QPushButton(tr("Gérer les répertoires locaux"), statsCard);
    manageFoldersButton->setObjectName(QStringLiteral("SecondaryButton"));
    manageFoldersButton->setStyleSheet(
        QStringLiteral("font-size:11px;padding:6px 8px;text-align:center;"));
    connect(manageFoldersButton, &QPushButton::clicked, this, [this]() { showSettingsDialog(); });
    statsLayout->addWidget(manageFoldersButton);
    layout->addWidget(statsCard);

    return sidebar;
}

QWidget* LauncherWindow::buildTopBar()
{
    auto* bar = new QWidget(this);
    bar->setObjectName(QStringLiteral("TopBar"));
    auto* layout = new QHBoxLayout(bar);
    layout->setContentsMargins(16, 12, 16, 12);
    layout->setSpacing(10);

    searchEdit_ = new QLineEdit(bar);
    searchEdit_->setObjectName(QStringLiteral("SearchEdit"));
    searchEdit_->setPlaceholderText(tr("Rechercher un jeu..."));
    searchEdit_->setClearButtonEnabled(true);
    searchEdit_->setMinimumHeight(38);
    connect(searchEdit_, &QLineEdit::textChanged, this, [this](const QString& text) {
        searchText_ = text.trimmed();
        rebuildAll();
    });
    layout->addWidget(searchEdit_, 1);

    auto* addButton = new QPushButton(tr("+ AJOUTER UN JEU"), bar);
    addButton->setObjectName(QStringLiteral("PrimaryButton"));
    addButton->setMinimumHeight(38);
    connect(addButton, &QPushButton::clicked, this, [this]() { showAddDialog(); });
    layout->addWidget(addButton);

    auto* scanButton = new QPushButton(tr("Scanner"), bar);
    scanButton->setToolTip(tr("Scanner un dossier à la recherche d'exécutables"));
    scanButton->setObjectName(QStringLiteral("SecondaryButton"));
    scanButton->setMinimumHeight(38);
    connect(scanButton, &QPushButton::clicked, this, [this]() { showScanDialog(); });
    layout->addWidget(scanButton);

    auto* panelButton = new QToolButton(bar);
    panelButton->setObjectName(QStringLiteral("IconButton"));
    panelButton->setText(QStringLiteral("☰"));
    panelButton->setToolTip(tr("Afficher / masquer le panneau latéral"));
    panelButton->setFixedSize(38, 38);
    panelButton->setCursor(Qt::PointingHandCursor);
    connect(panelButton, &QToolButton::clicked, this, [this]() {
        if (rightPanel_ != nullptr) {
            rightPanel_->setVisible(!rightPanel_->isVisible());
        }
    });
    layout->addWidget(panelButton);

    auto* settingsButton = new QToolButton(bar);
    settingsButton->setObjectName(QStringLiteral("IconButton"));
    settingsButton->setText(QStringLiteral("⚙"));
    settingsButton->setToolTip(tr("Paramètres"));
    settingsButton->setFixedSize(38, 38);
    settingsButton->setCursor(Qt::PointingHandCursor);
    connect(settingsButton, &QToolButton::clicked, this, [this]() { showSettingsDialog(); });
    layout->addWidget(settingsButton);

    return bar;
}

QWidget* LauncherWindow::buildHero()
{
    auto* hero = new QFrame(this);
    hero->setObjectName(QStringLiteral("Hero"));
    auto* layout = new QHBoxLayout(hero);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(18);

    heroCover_ = new QLabel(hero);
    heroCover_->setObjectName(QStringLiteral("HeroCover"));
    heroCover_->setFixedSize(252, 158);
    heroCover_->setAlignment(Qt::AlignCenter);
    layout->addWidget(heroCover_);

    auto* info = new QVBoxLayout();
    info->setSpacing(6);

    auto* titleRow = new QHBoxLayout();
    heroTitle_ = new QLabel(hero);
    heroTitle_->setObjectName(QStringLiteral("HeroTitle"));
    titleRow->addWidget(heroTitle_, 1);
    heroBadgeExe_ = new QLabel(hero);
    titleRow->addWidget(heroBadgeExe_);
    info->addLayout(titleRow);

    heroExeLabel_ = new QLabel(hero);
    heroExeLabel_->setObjectName(QStringLiteral("HeroInfo"));
    heroExeLabel_->setWordWrap(false);
    heroExeLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    info->addWidget(heroExeLabel_);

    heroArgsLabel_ = new QLabel(hero);
    heroArgsLabel_->setObjectName(QStringLiteral("HeroInfo"));
    heroArgsLabel_->setWordWrap(true);
    heroArgsLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    info->addWidget(heroArgsLabel_);

    heroMetaLabel_ = new QLabel(hero);
    heroMetaLabel_->setObjectName(QStringLiteral("HeroInfo"));
    heroMetaLabel_->setWordWrap(true);
    info->addWidget(heroMetaLabel_);

    heroStatusLabel_ = new QLabel(hero);
    heroStatusLabel_->setObjectName(QStringLiteral("HeroStatus"));
    info->addWidget(heroStatusLabel_);

    auto* buttons = new QHBoxLayout();
    buttons->setSpacing(10);
    heroLaunchButton_ = new QPushButton(tr("LANCER LE JEU"), hero);
    heroLaunchButton_->setObjectName(QStringLiteral("PrimaryButton"));
    heroLaunchButton_->setMinimumHeight(40);
    connect(heroLaunchButton_, &QPushButton::clicked, this, [this]() {
        if (!selectedId_.isEmpty()) {
            launchGame(selectedId_);
        }
    });
    buttons->addWidget(heroLaunchButton_);

    heroFolderButton_ = new QPushButton(tr("Ouvrir le dossier"), hero);
    heroFolderButton_->setObjectName(QStringLiteral("SecondaryButton"));
    heroFolderButton_->setMinimumHeight(40);
    connect(heroFolderButton_, &QPushButton::clicked, this, [this]() {
        if (const GameEntry* game = store_.findById(selectedId_)) {
            openGameFolder(*game);
        }
    });
    buttons->addWidget(heroFolderButton_);

    heroConfigButton_ = new QPushButton(tr("Configurer l'exécutable"), hero);
    heroConfigButton_->setObjectName(QStringLiteral("SecondaryButton"));
    heroConfigButton_->setMinimumHeight(40);
    connect(heroConfigButton_, &QPushButton::clicked, this, [this]() { showConfigureDialog(); });
    buttons->addWidget(heroConfigButton_);

    heroFavoriteButton_ = new QPushButton(tr("☆ Favori"), hero);
    heroFavoriteButton_->setObjectName(QStringLiteral("SecondaryButton"));
    heroFavoriteButton_->setMinimumHeight(40);
    connect(heroFavoriteButton_, &QPushButton::clicked, this, [this]() {
        if (!selectedId_.isEmpty()) {
            toggleFavorite(selectedId_);
        }
    });
    buttons->addWidget(heroFavoriteButton_);
    buttons->addStretch(1);
    info->addLayout(buttons);

    layout->addLayout(info, 1);
    return hero;
}

QWidget* LauncherWindow::buildGridArea()
{
    auto* area = new QWidget(this);
    area->setObjectName(QStringLiteral("GridArea"));
    auto* layout = new QVBoxLayout(area);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    chipBar_ = new QWidget(area);
    chipBar_->setObjectName(QStringLiteral("ChipBar"));
    chipLayout_ = new QHBoxLayout(chipBar_);
    chipLayout_->setContentsMargins(16, 0, 16, 0);
    chipLayout_->setSpacing(8);
    chipBar_->setVisible(false);
    layout->addWidget(chipBar_);

    auto* scroll = new QScrollArea(area);
    scroll->setObjectName(QStringLiteral("GridScroll"));
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setFrameShape(QFrame::NoFrame);

    gridContainer_ = new QWidget(scroll);
    gridContainer_->setObjectName(QStringLiteral("GridContainer"));
    gridLayout_ = new QGridLayout(gridContainer_);
    gridLayout_->setContentsMargins(16, 4, 16, 16);
    gridLayout_->setSpacing(14);
    gridLayout_->setAlignment(Qt::AlignTop);
    scroll->setWidget(gridContainer_);
    layout->addWidget(scroll, 1);
    return area;
}

QWidget* LauncherWindow::buildRightPanel()
{
    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("RightPanel"));
    panel->setFixedWidth(278);
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(16, 18, 16, 16);
    layout->setSpacing(10);

    auto makeTitle = [this, layout](const QString& text) {
        auto* label = new QLabel(text, this);
        label->setObjectName(QStringLiteral("SectionTitle"));
        layout->addWidget(label);
        return label;
    };
    auto makeSeparator = [this, layout]() {
        auto* line = new QFrame(this);
        line->setFrameShape(QFrame::HLine);
        line->setObjectName(QStringLiteral("Separator"));
        layout->addWidget(line);
    };

    makeTitle(tr("Configuration globale"));

    auto* defaultCaption = new QLabel(tr("Dossier par défaut"), this);
    defaultCaption->setObjectName(QStringLiteral("FieldCaption"));
    layout->addWidget(defaultCaption);
    defaultFolderLabel_ = new QLabel(this);
    defaultFolderLabel_->setObjectName(QStringLiteral("MutedLabel"));
    defaultFolderLabel_->setWordWrap(true);
    layout->addWidget(defaultFolderLabel_);
    auto* defaultButton = new QPushButton(tr("Choisir..."), this);
    defaultButton->setObjectName(QStringLiteral("SecondaryButton"));
    connect(defaultButton, &QPushButton::clicked, this, [this]() { chooseFolder(0); });
    layout->addWidget(defaultButton);

    auto* secondaryCaption = new QLabel(tr("Dossier secondaire"), this);
    secondaryCaption->setObjectName(QStringLiteral("FieldCaption"));
    layout->addWidget(secondaryCaption);
    secondaryFolderLabel_ = new QLabel(this);
    secondaryFolderLabel_->setObjectName(QStringLiteral("MutedLabel"));
    secondaryFolderLabel_->setWordWrap(true);
    layout->addWidget(secondaryFolderLabel_);
    auto* secondaryButton = new QPushButton(tr("Choisir..."), this);
    secondaryButton->setObjectName(QStringLiteral("SecondaryButton"));
    connect(secondaryButton, &QPushButton::clicked, this, [this]() { chooseFolder(1); });
    layout->addWidget(secondaryButton);

    makeSeparator();
    makeTitle(tr("Activité récente"));

    recentList_ = new QListWidget(this);
    recentList_->setObjectName(QStringLiteral("RecentList"));
    recentList_->setFixedHeight(252);
    connect(recentList_, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        const QString id = item->data(Qt::UserRole).toString();
        if (!id.isEmpty()) {
            applyView(View::Library);
            selectGame(id);
        }
    });
    layout->addWidget(recentList_);

    makeSeparator();
    makeTitle(tr("Raccourcis rapides"));

    auto* fullscreenButton = new QPushButton(tr("Mode plein écran"), this);
    fullscreenButton->setObjectName(QStringLiteral("SecondaryButton"));
    connect(fullscreenButton, &QPushButton::clicked, this, [this]() {
        if (windowState().testFlag(Qt::WindowFullScreen)) {
            showNormal();
        } else {
            showFullScreen();
        }
    });
    layout->addWidget(fullscreenButton);

    auto* taskManagerButton = new QPushButton(tr("Gestionnaire des tâches"), this);
    taskManagerButton->setObjectName(QStringLiteral("SecondaryButton"));
    connect(taskManagerButton, &QPushButton::clicked, this, [this]() {
        if (!openTaskManager()) {
            QMessageBox::information(this, tr("Gestionnaire des tâches"),
                                     tr("Aucun gestionnaire de tâches trouvé sur ce système."));
        }
    });
    layout->addWidget(taskManagerButton);

    auto* screenshotsButton = new QPushButton(tr("Dossier des captures d'écran"), this);
    screenshotsButton->setObjectName(QStringLiteral("SecondaryButton"));
    connect(screenshotsButton, &QPushButton::clicked, this, [this]() {
        QString folder = settings_.screenshotsFolder;
        if (folder.isEmpty()) {
            folder = QDir(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation))
                         .filePath(QStringLiteral("Screenshots"));
        }
        QDir().mkpath(folder);
        QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
    });
    layout->addWidget(screenshotsButton);

    auto* dataFolderButton = new QPushButton(tr("Dossier des données locales"), this);
    dataFolderButton->setObjectName(QStringLiteral("SecondaryButton"));
    connect(dataFolderButton, &QPushButton::clicked, this, [this]() {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(store_.filePath()).absolutePath()));
    });
    layout->addWidget(dataFolderButton);

    layout->addStretch(1);
    return panel;
}

void LauncherWindow::buildStatusBar()
{
    auto* bar = statusBar();
    bar->setObjectName(QStringLiteral("StatusBar"));
    bar->setMinimumHeight(26);
    statusGamesLabel_ = new QLabel(this);
    statusGamesLabel_->setObjectName(QStringLiteral("StatusGames"));
    bar->addWidget(statusGamesLabel_, 1);

    // Progression indéterminée : visible (et animée par Qt) uniquement
    // quand un jeu tourne ; entièrement inactive le reste du temps.
    busyBar_ = new QProgressBar(this);
    busyBar_->setObjectName(QStringLiteral("BusyBar"));
    busyBar_->setRange(0, 0);
    busyBar_->setFixedWidth(110);
    busyBar_->setFixedHeight(14);
    busyBar_->setTextVisible(false);
    busyBar_->setVisible(false);
    bar->addPermanentWidget(busyBar_);
    statusRunningLabel_ = new QLabel(this);
    statusRunningLabel_->setObjectName(QStringLiteral("StatusRunning"));
    bar->addPermanentWidget(statusRunningLabel_);
}

// --- Affichage -------------------------------------------------------------

QVector<const GameEntry*> LauncherWindow::visibleGames() const
{
    QVector<const GameEntry*> result;
    result.reserve(store_.games().size());

    const QString needle = searchText_.toLower();
    for (const GameEntry& game : store_.games()) {
        if (view_ == View::Favorites && !game.favorite) {
            continue;
        }
        if (view_ == View::Categories && !activeCategory_.isEmpty()) {
            const bool matches = activeIsTag_
                ? game.tags.contains(activeCategory_, Qt::CaseInsensitive)
                : game.category.compare(activeCategory_, Qt::CaseInsensitive) == 0;
            if (!matches) {
                continue;
            }
        }
        if (!needle.isEmpty()) {
            const bool matches = game.name.toLower().contains(needle)
                || game.executablePath.toLower().contains(needle)
                || game.category.toLower().contains(needle);
            if (!matches) {
                continue;
            }
        }
        result.append(&game);
    }

    if (view_ == View::Recent) {
        std::sort(result.begin(), result.end(), [](const GameEntry* a, const GameEntry* b) {
            if (a->lastPlayed != b->lastPlayed) {
                return a->lastPlayed > b->lastPlayed; // Invalide = en dernier.
            }
            return a->name.compare(b->name, Qt::CaseInsensitive) < 0;
        });
    } else {
        std::sort(result.begin(), result.end(), [](const GameEntry* a, const GameEntry* b) {
            if (a->favorite != b->favorite) {
                return a->favorite; // Favoris d'abord.
            }
            return a->name.compare(b->name, Qt::CaseInsensitive) < 0;
        });
    }
    return result;
}

void LauncherWindow::rebuildAll()
{
    const QVector<const GameEntry*> visible = visibleGames();
    bool selectedVisible = false;
    for (const GameEntry* game : visible) {
        if (game->id == selectedId_) {
            selectedVisible = true;
            break;
        }
    }
    if (!selectedVisible) {
        selectedId_ = visible.isEmpty() ? QString() : visible.first()->id;
    }

    refreshStats();
    refreshHero();
    refreshChips();
    rebuildGrid();
    refreshRecent();
    refreshStatusBar();

    defaultFolderLabel_->setText(settings_.defaultScanFolder.isEmpty()
                                     ? tr("Non défini")
                                     : settings_.defaultScanFolder);
    defaultFolderLabel_->setToolTip(settings_.defaultScanFolder);
    secondaryFolderLabel_->setText(settings_.secondaryFolder.isEmpty()
                                       ? tr("Non défini")
                                       : settings_.secondaryFolder);
    secondaryFolderLabel_->setToolTip(settings_.secondaryFolder);
}

void LauncherWindow::rebuildGrid()
{
    clearLayout(gridLayout_);
    cardWidgets_.clear();
    for (int column = 0; column < kGridColumns; ++column) {
        gridLayout_->setColumnStretch(column, 1);
    }

    const QVector<const GameEntry*> games = visibleGames();
    int row = 0;
    int column = 0;
    int cardIndex = 0;

    for (const GameEntry* gamePtr : games) {
        const GameEntry& game = *gamePtr;
        const QString id = game.id;

        auto* card = new QFrame(gridContainer_);
        card->setObjectName(QStringLiteral("GameCard"));
        card->setProperty("gameId", id);
        card->setProperty("selected", id == selectedId_);
        card->setCursor(Qt::PointingHandCursor);
        card->setFixedHeight(248);

        auto* cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(10, 10, 10, 10);
        cardLayout->setSpacing(6);

        // Jaquette + badge d'état en surimpression.
        auto* coverBox = new QWidget(card);
        coverBox->setFixedHeight(128);
        auto* coverGrid = new QGridLayout(coverBox);
        coverGrid->setContentsMargins(0, 0, 0, 0);
        coverGrid->setSpacing(0);
        auto* coverLabel = new QLabel(coverBox);
        coverLabel->setAlignment(Qt::AlignCenter);
        const QPixmap normalCover = coverPixmap(game, 330, 124);
        const QPixmap zoomCover = coverPixmap(game, 330, 124, true);
        coverLabel->setPixmap(normalCover);
        coverGrid->addWidget(coverLabel, 0, 0, Qt::AlignCenter);
        auto* badge = new QLabel(coverBox);
        badge->setObjectName(QStringLiteral("CardBadge"));
        badge->setStyleSheet(QString::fromLatin1(badgeStyleSheet(launcher_.isRunning(id))));
        badge->setText(launcher_.isRunning(id) ? tr("En cours...") : tr("Prêt"));
        coverGrid->addWidget(badge, 0, 0, Qt::AlignLeft | Qt::AlignTop);
        if (game.favorite) {
            auto* star = new QLabel(QStringLiteral("★"), coverBox);
            star->setStyleSheet(QStringLiteral("color:#facc15;font-size:16px;font-weight:700;"));
            coverGrid->addWidget(star, 0, 0, Qt::AlignRight | Qt::AlignTop);
        }
        cardLayout->addWidget(coverBox);

        auto* nameLabel = new QLabel(game.name, card);
        nameLabel->setObjectName(QStringLiteral("CardTitle"));
        cardLayout->addWidget(nameLabel);

        QString info = game.category.isEmpty() ? tr("Sans catégorie") : game.category;
        if (game.playTimeSeconds > 0) {
            info += QStringLiteral(" • ") + formatDuration(game.playTimeSeconds);
        }
        auto* infoLabel = new QLabel(info, card);
        infoLabel->setObjectName(QStringLiteral("CardSub"));
        cardLayout->addWidget(infoLabel);

        auto* bottomRow = new QHBoxLayout();
        auto* launchButton = new QPushButton(tr("LANCER"), card);
        launchButton->setObjectName(QStringLiteral("SmallPrimaryButton"));
        launchButton->setEnabled(!launcher_.isRunning(id));
        if (launcher_.isRunning(id)) {
            launchButton->setText(tr("EN COURS"));
        }
        connect(launchButton, &QPushButton::clicked, this, [this, id]() { launchGame(id); });
        bottomRow->addWidget(launchButton, 1);

        auto* favoriteButton = new QPushButton(game.favorite ? QStringLiteral("★") : QStringLiteral("☆"), card);
        favoriteButton->setObjectName(QStringLiteral("StarButton"));
        favoriteButton->setToolTip(game.favorite ? tr("Retirer des favoris") : tr("Ajouter aux favoris"));
        connect(favoriteButton, &QPushButton::clicked, this, [this, id]() { toggleFavorite(id); });
        bottomRow->addWidget(favoriteButton);
        cardLayout->addLayout(bottomRow);

        installCardEventFilter(card, this);
        gridLayout_->addWidget(card, row, column);

        // Apparition en fondu cascade (12 cartes max, hors recherche où la
        // grille est reconstruite à chaque frappe). Effet retiré à la fin.
        if (searchText_.isEmpty() && cardIndex < 12) {
            auto* effect = new QGraphicsOpacityEffect(card);
            effect->setOpacity(0.0);
            card->setGraphicsEffect(effect);
            auto* animation = new QPropertyAnimation(effect, "opacity", card);
            animation->setDuration(180);
            animation->setStartValue(0.0);
            animation->setEndValue(1.0);
            // setGraphicsEffect(nullptr) détruit l'effet : ne pas y toucher ensuite.
            QObject::connect(animation, &QPropertyAnimation::finished, effect,
                             [card]() { card->setGraphicsEffect(nullptr); });
            const int delayMs = cardIndex * 28;
            QTimer::singleShot(delayMs, card, [animation]() {
                animation->start(QAbstractAnimation::DeleteWhenStopped);
            });
        }
        ++cardIndex;

        CardWidgets widgets;
        widgets.badge = badge;
        widgets.launchButton = launchButton;
        widgets.coverLabel = coverLabel;
        widgets.normalCover = normalCover;
        widgets.zoomCover = zoomCover;
        cardWidgets_.insert(id, widgets);

        ++column;
        if (column >= kGridColumns) {
            column = 0;
            ++row;
        }
    }

    // Carte « + » pour ajouter un jeu.
    auto* addCard = new QFrame(gridContainer_);
    addCard->setObjectName(QStringLiteral("AddCard"));
    addCard->setProperty("addGame", true);
    addCard->setCursor(Qt::PointingHandCursor);
    addCard->setFixedHeight(248);
    auto* addLayout = new QVBoxLayout(addCard);
    addLayout->setAlignment(Qt::AlignCenter);
    auto* plusLabel = new QLabel(QStringLiteral("+"), addCard);
    plusLabel->setObjectName(QStringLiteral("AddPlus"));
    plusLabel->setAlignment(Qt::AlignCenter);
    addLayout->addWidget(plusLabel);
    auto* addText = new QLabel(tr("Ajouter un jeu local"), addCard);
    addText->setObjectName(QStringLiteral("MutedLabel"));
    addText->setAlignment(Qt::AlignCenter);
    addLayout->addWidget(addText);
    auto* addHint = new QLabel(tr("Choisir un exécutable déjà installé"), addCard);
    addHint->setObjectName(QStringLiteral("MutedLabel"));
    addHint->setAlignment(Qt::AlignCenter);
    addLayout->addWidget(addHint);
    installCardEventFilter(addCard, this);
    gridLayout_->addWidget(addCard, row, column);

    // L'espace vertical restant va à une rangée vide : les cartes gardent
    // leur hauteur naturelle au lieu de s'étirer sur toute la zone.
    gridLayout_->setRowStretch(row + 1, 1);
}

void LauncherWindow::refreshHero()
{
    const GameEntry* game = store_.findById(selectedId_);
    if (game == nullptr) {
        heroCover_->setPixmap(QPixmap());
        heroAnimatedForId_.clear();
        heroCoverZoomed_ = false;
        heroCover_->setText(tr("Aucun jeu"));
        heroTitle_->setText(tr("Aucun jeu sélectionné"));
        heroBadgeExe_->setText(QString());
        heroBadgeExe_->setStyleSheet(QString());
        heroExeLabel_->setText(tr("Ajoutez votre premier jeu local pour commencer."));
        heroArgsLabel_->setVisible(false);
        heroMetaLabel_->setText(QString());
        heroStatusLabel_->setText(tr("Votre bibliothèque est vide pour le moment."));
        heroLaunchButton_->setEnabled(false);
        heroFolderButton_->setEnabled(false);
        heroConfigButton_->setEnabled(false);
        heroFavoriteButton_->setEnabled(false);
        return;
    }

    heroCover_->setText(QString());
    heroNormalCover_ = coverPixmap(*game, 252, 158);
    heroZoomCover_ = coverPixmap(*game, 252, 158, true);
    heroCoverZoomed_ = false;
    heroCover_->setPixmap(heroNormalCover_);
    if (heroAnimatedForId_ != game->id) {
        // Nouveau jeu sélectionné : court fondu de la jaquette (220 ms),
        // rien de tout cela n'est rejoué si la sélection ne change pas.
        heroAnimatedForId_ = game->id;
        animateOpacity(heroCover_, 0.35, 220);
    }
    heroTitle_->setText(game->name);

    const bool exeFound = game->isExecutableFound();
    heroBadgeExe_->setText(exeFound ? tr("EXÉCUTABLE CONFIGURÉ") : tr("EXÉCUTABLE INTROUVABLE"));
    heroBadgeExe_->setStyleSheet(
        exeFound
            ? QStringLiteral("background:#064e3b;color:#6ee7b7;border:1px solid #059669;"
                             "border-radius:8px;padding:2px 8px;font-size:10px;font-weight:700;")
            : QStringLiteral("background:#7f1d1d;color:#fca5a5;border:1px solid #dc2626;"
                             "border-radius:8px;padding:2px 8px;font-size:10px;font-weight:700;"));

    heroExeLabel_->setText(QFontMetrics(heroExeLabel_->font())
                               .elidedText(game->executablePath, Qt::ElideMiddle, 640));
    heroExeLabel_->setToolTip(game->executablePath);
    heroArgsLabel_->setText(tr("Arguments : %1").arg(game->arguments));
    heroArgsLabel_->setVisible(!game->arguments.isEmpty());

    QString meta = tr("%1 joués • lancé %2 • %3")
                       .arg(formatDuration(game->playTimeSeconds),
                            formatTimeAgo(game->lastPlayed),
                            game->category.isEmpty() ? tr("Sans catégorie") : game->category);
    if (!game->tags.isEmpty()) {
        meta += QStringLiteral(" • ") + game->tags.join(QStringLiteral(", "));
    }
    heroMetaLabel_->setText(meta);

    heroLaunchButton_->setEnabled(true);
    heroFolderButton_->setEnabled(true);
    heroConfigButton_->setEnabled(true);
    heroFavoriteButton_->setEnabled(true);
    heroFavoriteButton_->setText(game->favorite ? tr("★ Favori") : tr("☆ Favori"));
    refreshDynamicStates();
}

void LauncherWindow::refreshStats()
{
    const LibraryStats stats =
        computeStats(store_.games(), QFileInfo(store_.filePath()).absolutePath());

    // Une seule ligne visible ; le détail complet est dans l'infobulle.
    statGamesLabel_->setText(tr("%1 jeux • %2 joués")
                                 .arg(stats.gameCount)
                                 .arg(formatDuration(stats.totalPlayTimeSeconds)));
    statGamesLabel_->setToolTip(
        tr("%1 jeux installés (%2 favoris)\nTemps total joué : %3\nDisque : %4 libre / %5\n"
           "Exécutables connus : %6")
            .arg(stats.gameCount)
            .arg(stats.favoriteCount)
            .arg(formatDuration(stats.totalPlayTimeSeconds))
            .arg(formatBytes(stats.diskFreeBytes))
            .arg(formatBytes(stats.diskTotalBytes))
            .arg(formatBytes(stats.knownExecutablesBytes)));
    statTimeLabel_->setVisible(false);
    statDiskLabel_->setVisible(false);
}

void LauncherWindow::refreshRecent()
{
    recentList_->clear();
    QVector<const GameEntry*> played;
    for (const GameEntry& game : store_.games()) {
        if (game.lastPlayed.isValid()) {
            played.append(&game);
        }
    }
    std::sort(played.begin(), played.end(), [](const GameEntry* a, const GameEntry* b) {
        return a->lastPlayed > b->lastPlayed;
    });
    for (const GameEntry* game : played) {
        if (recentList_->count() >= 6) {
            break;
        }
        auto* item = new QListWidgetItem(
            QStringLiteral("%1\n%2 • %3")
                .arg(game->name, formatTimeAgo(game->lastPlayed),
                     formatDuration(game->playTimeSeconds)),
            recentList_);
        item->setData(Qt::UserRole, game->id);
        item->setToolTip(game->executablePath);
    }
    if (recentList_->count() == 0) {
        auto* item = new QListWidgetItem(tr("Aucun jeu lancé pour le moment"), recentList_);
        item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
    }
}

void LauncherWindow::refreshChips()
{
    chipBar_->setVisible(view_ == View::Categories);
    clearLayout(chipLayout_);
    if (view_ != View::Categories) {
        return;
    }

    auto makeChip = [this](const QString& text, bool checked, bool isTag, const QString& value) {
        auto* chip = new QPushButton(text, chipBar_);
        chip->setObjectName(QStringLiteral("ChipButton"));
        chip->setCheckable(true);
        chip->setChecked(checked);
        chip->setCursor(Qt::PointingHandCursor);
        connect(chip, &QPushButton::clicked, this, [this, isTag, value]() {
            activeIsTag_ = isTag;
            activeCategory_ = value;
            refreshChips();
            rebuildGrid();
        });
        chipLayout_->addWidget(chip);
    };

    makeChip(tr("Toutes"), activeCategory_.isEmpty(), false, QString());
    for (const QString& category : store_.categories()) {
        makeChip(category, !activeIsTag_ && activeCategory_ == category, false, category);
    }
    for (const QString& tag : store_.allTags()) {
        makeChip(QStringLiteral("#") + tag, activeIsTag_ && activeCategory_ == tag, true, tag);
    }
    chipLayout_->addStretch(1);
}

void LauncherWindow::refreshStatusBar()
{
    statusGamesLabel_->setText(tr("●  %1 jeu(x) répertorié(s)").arg(store_.count()));

    const QVector<RunningProcess> running = launcher_.runningProcesses();
    if (busyBar_ != nullptr) {
        busyBar_->setVisible(!running.isEmpty());
    }
    if (running.isEmpty()) {
        statusRunningLabel_->setText(tr("Aucun jeu en cours"));
    } else {
        QStringList names;
        for (const RunningProcess& info : running) {
            const GameEntry* game = store_.findById(info.gameId);
            names.append(game != nullptr ? game->name : info.gameId);
        }
        statusRunningLabel_->setText(tr("En cours : %1").arg(names.join(QStringLiteral(", "))));
    }
}

void LauncherWindow::refreshDynamicStates()
{
    for (auto it = cardWidgets_.begin(); it != cardWidgets_.end(); ++it) {
        const bool running = launcher_.isRunning(it.key());
        if (it.value().badge != nullptr) {
            it.value().badge->setStyleSheet(QString::fromLatin1(badgeStyleSheet(running)));
            it.value().badge->setText(running ? tr("En cours...") : tr("Prêt"));
        }
        if (it.value().launchButton != nullptr) {
            it.value().launchButton->setEnabled(!running);
            it.value().launchButton->setText(running ? tr("EN COURS") : tr("LANCER"));
        }
    }

    const GameEntry* selected = store_.findById(selectedId_);
    if (selected != nullptr && heroStatusLabel_ != nullptr) {
        bool running = false;
        qint64 sessionSeconds = 0;
        for (const RunningProcess& info : launcher_.runningProcesses()) {
            if (info.gameId == selectedId_) {
                running = true;
                sessionSeconds = qMax<qint64>(
                    0, info.startedAt.secsTo(QDateTime::currentDateTimeUtc()));
                break;
            }
        }
        if (running) {
            heroStatusLabel_->setText(
                tr("● En cours d'exécution — session de %1").arg(formatDuration(sessionSeconds)));
            heroStatusLabel_->setStyleSheet(QStringLiteral("color:#22d3ee;font-weight:700;"));
            heroLaunchButton_->setEnabled(false);
            heroLaunchButton_->setText(tr("EN COURS..."));
        } else {
            heroStatusLabel_->setText(selected->isExecutableFound()
                                          ? tr("● Prêt à lancer")
                                          : tr("● Exécutable introuvable — vérifiez la configuration"));
            heroStatusLabel_->setStyleSheet(selected->isExecutableFound()
                                                ? QStringLiteral("color:#34d399;font-weight:700;")
                                                : QStringLiteral("color:#f87171;font-weight:700;"));
            heroLaunchButton_->setEnabled(true);
            heroLaunchButton_->setText(tr("LANCER LE JEU"));
        }
    }
    refreshStatusBar();
}

void LauncherWindow::applyView(View view)
{
    view_ = view;
    activeCategory_.clear();
    activeIsTag_ = false;

    if (QAbstractButton* button = navGroup_->button(static_cast<int>(view))) {
        button->setChecked(true);
    }
    rebuildAll();
}

void LauncherWindow::selectGame(const QString& id)
{
    if (selectedId_ == id) {
        refreshHero();
        return;
    }
    selectedId_ = id;
    refreshHero();
    // Reconstruction différée : selectGame() est souvent appelé depuis le
    // filtre d'événements d'une carte ; détruire la grille pendant la
    // distribution de l'événement de clic serait dangereux.
    QTimer::singleShot(0, this, [this]() { rebuildGrid(); });
}

// --- Actions ---------------------------------------------------------------

void LauncherWindow::launchGame(const QString& id)
{
    GameEntry* game = store_.findById(id);
    if (game == nullptr) {
        return;
    }
    const QString name = game->name;
    QString error;
    if (!launcher_.launch(*game, &error)) {
        if (!launcher_.isRunning(id)) {
            QMessageBox::warning(this, tr("Lancement impossible"), error);
        }
        return;
    }
    store_.touchPlayed(id);
    saveStore(false);
    selectedId_ = id;
    refreshHero();
    refreshRecent();
    refreshDynamicStates();
    statusBar()->showMessage(tr("Lancement de « %1 »...").arg(name), 4000);
}

void LauncherWindow::toggleFavorite(const QString& id)
{
    GameEntry* game = store_.findById(id);
    if (game == nullptr) {
        return;
    }
    game->favorite = !game->favorite;
    saveStore();
    // Différé : appelé depuis le bouton étoile d'une carte, que
    // rebuildAll() détruirait pendant la gestion du clic.
    QTimer::singleShot(0, this, [this]() { rebuildAll(); });
}

void LauncherWindow::openGameFolder(const GameEntry& entry)
{
    QString folder = entry.workingDir;
    if (folder.isEmpty() || !QFileInfo(folder).isDir()) {
        folder = QFileInfo(entry.executablePath).absolutePath();
    }
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(folder))) {
        statusBar()->showMessage(tr("Impossible d'ouvrir le dossier : %1").arg(folder), 5000);
    }
}

void LauncherWindow::showAddDialog()
{
    GameDialog dialog(this, nullptr, store_.categories());
    dialog.exec();
    if (dialog.outcome() != GameDialog::Outcome::Save) {
        return;
    }
    const QString id = store_.add(dialog.resultEntry());
    if (id.isEmpty()) {
        QMessageBox::warning(this, tr("Jeu déjà présent"),
                             tr("Un jeu avec le même exécutable est déjà dans votre "
                                "bibliothèque."));
        return;
    }
    saveStore();
    selectedId_ = id;
    rebuildAll();
    statusBar()->showMessage(tr("Jeu ajouté à la bibliothèque locale."), 4000);
}

void LauncherWindow::showConfigureDialog()
{
    const GameEntry* game = store_.findById(selectedId_);
    if (game == nullptr) {
        return;
    }
    GameDialog dialog(this, game, store_.categories());
    dialog.exec();
    switch (dialog.outcome()) {
    case GameDialog::Outcome::Save: {
        store_.update(dialog.resultEntry());
        saveStore();
        rebuildAll();
        break;
    }
    case GameDialog::Outcome::Delete: {
        store_.removeById(game->id);
        selectedId_ = QString();
        saveStore();
        rebuildAll();
        statusBar()->showMessage(tr("Jeu supprimé de la bibliothèque."), 4000);
        break;
    }
    case GameDialog::Outcome::Cancelled:
        break;
    }
}

void LauncherWindow::showScanDialog()
{
    const QString start = settings_.defaultScanFolder.isEmpty()
        || !QDir(settings_.defaultScanFolder).exists()
        ? QDir::homePath()
        : settings_.defaultScanFolder;
    const QString folder = QFileDialog::getExistingDirectory(
        this, tr("Choisir le dossier à scanner"), start);
    if (folder.isEmpty()) {
        return;
    }

    QApplication::setOverrideCursor(Qt::WaitCursor);
    ScanOptions options = platformScanOptions(settings_.recursiveScan);
    const QVector<DiscoveredGame> discovered = scanFolder(folder, options);
    QApplication::restoreOverrideCursor();

    QVector<DiscoveredGame> fresh;
    for (const DiscoveredGame& candidate : discovered) {
        if (store_.findByExecutable(candidate.exePath) == nullptr) {
            fresh.append(candidate);
        }
    }
    if (fresh.isEmpty()) {
        QMessageBox::information(
            this, tr("Scan terminé"),
            tr("Aucun nouvel exécutable trouvé dans :\n%1\n\n"
               "Les jeux déjà présents dans la bibliothèque ont été exclus.")
                .arg(folder));
        return;
    }

    ScanDialog dialog(fresh, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const QVector<DiscoveredGame> chosen = dialog.selectedGames();
    QString firstId;
    for (const DiscoveredGame& candidate : chosen) {
        GameEntry entry;
        entry.name = candidate.name;
        entry.executablePath = candidate.exePath;
        entry.workingDir = candidate.workingDir;
        const QString id = store_.add(entry);
        if (!id.isEmpty() && firstId.isEmpty()) {
            firstId = id;
        }
    }
    if (!firstId.isEmpty()) {
        saveStore();
        selectedId_ = firstId;
    }
    rebuildAll();
    statusBar()->showMessage(
        tr("Scan terminé : %1 jeu(x) ajouté(s) à la bibliothèque.").arg(chosen.size()), 5000);
}

void LauncherWindow::showSettingsDialog()
{
    SettingsDialog dialog(settings_, QFileInfo(store_.filePath()).absolutePath(), this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    settings_ = dialog.resultSettings();
    saveSettings();
    rebuildAll();
    statusBar()->showMessage(tr("Paramètres enregistrés localement."), 3000);
}

void LauncherWindow::chooseFolder(int which)
{
    QString& target = (which == 0) ? settings_.defaultScanFolder : settings_.secondaryFolder;
    const QString title = (which == 0) ? tr("Dossier par défaut") : tr("Dossier secondaire");
    const QString start = target.isEmpty() || !QDir(target).exists() ? QDir::homePath() : target;
    const QString folder = QFileDialog::getExistingDirectory(this, title, start);
    if (folder.isEmpty()) {
        return;
    }
    target = folder;
    saveSettings();
    rebuildAll();
}

bool LauncherWindow::saveStore(bool warnUser)
{
    QString error;
    if (store_.save(&error)) {
        return true;
    }
    if (warnUser) {
        QMessageBox::warning(this, tr("Sauvegarde impossible"), error);
    } else {
        statusBar()->showMessage(tr("Échec de sauvegarde : %1").arg(error), 6000);
    }
    return false;
}

bool LauncherWindow::saveSettings()
{
    QString error;
    if (settings_.save(settingsPath_, &error)) {
        return true;
    }
    QMessageBox::warning(this, tr("Paramètres non enregistrés"), error);
    return false;
}

// --- Événements --------------------------------------------------------------

bool LauncherWindow::eventFilter(QObject* watched, QEvent* event)
{
    // Survol : zoom optique de la jaquette (échange de pixmap en cache,
    // aucun timer — le coût est nul hors du passage de la souris).
    if (event->type() == QEvent::HoverEnter || event->type() == QEvent::HoverLeave) {
        const bool entering = event->type() == QEvent::HoverEnter;
        if (watched == heroCover_) {
            if (entering && !heroCoverZoomed_ && !heroZoomCover_.isNull()) {
                heroCover_->setPixmap(heroZoomCover_);
                heroCoverZoomed_ = true;
            } else if (!entering && heroCoverZoomed_) {
                heroCover_->setPixmap(heroNormalCover_);
                heroCoverZoomed_ = false;
            }
            return false;
        }
        QObject* current = watched;
        while (current != nullptr) {
            const QString gameId = current->property("gameId").toString();
            if (!gameId.isEmpty()) {
                auto it = cardWidgets_.find(gameId);
                if (it != cardWidgets_.end() && it->coverLabel != nullptr) {
                    if (entering && !it->coverZoomed && !it->zoomCover.isNull()) {
                        it->coverLabel->setPixmap(it->zoomCover);
                        it->coverZoomed = true;
                    } else if (!entering && it->coverZoomed) {
                        it->coverLabel->setPixmap(it->normalCover);
                        it->coverZoomed = false;
                    }
                }
                break;
            }
            current = current->parent();
        }
        return false;
    }

    if (event->type() == QEvent::MouseButtonPress
        || event->type() == QEvent::MouseButtonDblClick) {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        QObject* current = watched;
        while (current != nullptr) {
            if (current->property("addGame").toBool()) {
                if (event->type() == QEvent::MouseButtonPress
                    && mouseEvent->button() == Qt::LeftButton) {
                    // Différé : le dialogue peut reconstruire la grille.
                    QTimer::singleShot(0, this, [this]() { showAddDialog(); });
                    return true;
                }
                break;
            }
            const QString gameId = current->property("gameId").toString();
            if (!gameId.isEmpty()) {
                if (event->type() == QEvent::MouseButtonDblClick
                    && mouseEvent->button() == Qt::LeftButton) {
                    selectGame(gameId);
                    launchGame(gameId);
                    return true;
                }
                if (event->type() == QEvent::MouseButtonPress) {
                    if (mouseEvent->button() == Qt::LeftButton) {
                        selectGame(gameId);
                    } else if (mouseEvent->button() == Qt::RightButton) {
                        selectGame(gameId);
                        auto* watchedWidget = qobject_cast<QWidget*>(watched);
                        const QPoint pos = watchedWidget != nullptr
                            ? watchedWidget->mapToGlobal(mouseEvent->pos())
                            : QCursor::pos();
                        // Menu différé : ses actions peuvent reconstruire la grille.
                        QTimer::singleShot(0, this, [this, gameId, pos]() {
                            const GameEntry* game = store_.findById(gameId);
                            if (game == nullptr) {
                                return;
                            }
                            QMenu menu(this);
                            menu.addAction(tr("Lancer le jeu"), this,
                                           [this, gameId]() { launchGame(gameId); });
                            menu.addAction(tr("Ouvrir le dossier"), this,
                                           [this, gameId]() {
                                               if (const GameEntry* g = store_.findById(gameId)) {
                                                   openGameFolder(*g);
                                               }
                                           });
                            menu.addAction(game->favorite ? tr("Retirer des favoris")
                                                          : tr("Ajouter aux favoris"),
                                           this, [this, gameId]() { toggleFavorite(gameId); });
                            menu.addSeparator();
                            menu.addAction(tr("Configurer..."), this,
                                           [this]() { showConfigureDialog(); });
                            menu.exec(pos);
                        });
                        return true;
                    }
                }
                break;
            }
            current = current->parent();
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

} // namespace nexus
