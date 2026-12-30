# NEXUS LOCAL

**Gestionnaire de bibliothèque de jeux 100 % local** — centralisez et lancez les jeux
déjà installés sur votre PC, sans serveur, sans boutique, sans compte.

- Données stockées localement en JSON (`games.json` + `settings.json`)
- Lancement détaché des exécutables, suivi du temps de jeu
- Recherche en temps réel, favoris, catégories/tags, récents
- Scan automatique d'un dossier à la recherche d'exécutables
- Interface sombre (coins arrondis, accents bleu/cyan), démarrage instantané
- Windows, Linux et macOS

![Interface](https://img.shields.io/badge/Qt-6-41CD52?logo=qt) ![C++](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=c%2B%2B) ![Licence](https://img.shields.io/badge/licence-MIT-green)

---

## Choix technique

| Critère | **Qt 6 Widgets + C++17 (retenu)** | Dear ImGui + SDL | Qt 6 QML |
|---|---|---|---|
| Dialogues natifs (fichiers, dossiers) | ✅ intégrés | ❌ à implémenter | ✅ via `FileDialog` |
| Lancement de processus / surveillance | ✅ `QProcess` | ⚠️ manuel par OS | ✅ `QProcess` côté C++ |
| Rendu de l'interface | ✅ QSS (dégradés, arrondis, `:hover`) | ✅ très flexible, mais « outil dev » | ✅ le plus « moderne » |
| Embarquement mémoire | Faible (pas de moteur QML) | Très faible | Moyen (+ moteur JS/QML) |
| Accessibilité / packaging | ✅ `windeployqt`, `macdeployqt` | ⚠️ manuel | ✅ |
| Mise en route MVP | ✅ rapide, code C++ classique | Moyenne | Moyenne (aller-retour QML/C++) |

**Décision : Qt 6 Widgets, C++17.** Pour un launcher personnel devant lancer des
processus, ouvrir des dialogues natifs et afficher des jaquettes, Widgets offre le
meilleur rapport fiabilité/simplicité/consommation. Le cœur logique
(`src/core/`) est totalement indépendant de l'interface : une migration vers QML
plus tard ne toucherait que `src/app/`.

Points d'architecture notables :

- **Aucun `Q_OBJECT` custom** : les connexions passent par des lambdas et un
  `QTimer` de polling (1 s). Binaire simple, démarrage rapide, aucun moc requis.
- **Persistance atomique** via `QSaveFile` : `games.json` ne peut pas être
  corrompu par une coupure pendant l'écriture.
- **Lancement détaché** (`QProcess::startDetached`) + suivi par PID
  (`kill(pid, 0)` / `OpenProcess`) : l'interface ne bloque jamais et le processus
  est surveillé en arrière-plan avec un coût CPU quasi nul.
- **Scan multiplateforme** : extensions par OS (`.exe/.bat/.cmd` sous Windows,
  bundles `.app` sous macOS, binaires + bit exécutable sous Linux, y compris
  sans extension).

---

## Architecture du projet

```
launcher-games/
├── CMakeLists.txt               # Build (bibliothèque cœur + app + tests)
├── README.md
├── LICENSE
├── resources.qrc                # Ressources embarquées (feuille de style)
├── assets/
│   └── style.qss                # Thème sombre NEXUS LOCAL
├── src/
│   ├── core/                    # Logique métier, indépendante de l'UI (QtCore seul)
│   │   ├── game_entry.h/.cpp        # Modèle d'un jeu + sérialisation JSON
│   │   ├── library_store.h/.cpp     # games.json : chargement, sauvegarde, CRUD
│   │   ├── app_settings.h/.cpp      # settings.json : dossiers, options de scan
│   │   ├── data_paths.h/.cpp        # Résolution du dossier de données (+ portable)
│   │   ├── process_launcher.h/.cpp  # Lancement détaché + suivi PID + temps de jeu
│   │   ├── folder_scanner.h/.cpp    # Détection d'exécutables dans un dossier
│   │   ├── library_stats.h/.cpp     # Statistiques (compteurs, disque via QStorageInfo)
│   │   └── format_utils.h/.cpp      # Durées, tailles, dates (« il y a 2 j »…)
│   └── app/                     # Interface Qt Widgets
│       ├── main.cpp                 # Point d'entrée (Fusion + QSS, icône dessinée)
│       ├── launcher_window.h/.cpp   # Fenêtre principale (4 zones + barre de statut)
│       ├── game_dialog.h/.cpp       # Ajouter / configurer / supprimer un jeu
│       ├── scan_dialog.h/.cpp       # Résultats du scan (liste à cocher)
│       └── settings_dialog.h/.cpp   # Paramètres système
└── tests/
    └── core_tests.cpp           # Tests du cœur (61 vérifications, sans écran)
```

Dépendances : **Qt 6 (Core, Gui, Widgets)** et un compilateur C++17. Rien d'autre.

---

## Compilation

Prérequis : CMake ≥ 3.16, Qt 6 (développé et testé avec Qt 6.12 ; toute version
6.x ≥ 6.5 convient), compilateur C++17.

### Linux (Debian/Ubuntu)

```bash
sudo apt install build-essential cmake qt6-base-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/nexus_local
```

Fedora : `sudo dnf install gcc-c++ cmake qt6-qtbase-devel` puis les mêmes commandes.

### Windows

1. Installez Qt (installeur en ligne sur qt.io) avec un kit MSVC 2022 64-bit
   (ou MinGW), ainsi que Visual Studio 2022 (charge « Développement Desktop en C++ »).
2. Depuis un prompt « x64 Native Tools Command Prompt for VS 2022 » :

```bat
cmake -S . -B build -DCMAKE_PREFIX_PATH="C:/Qt/6.12.1/msvc2022_64"
cmake --build build --config Release
build\Release\nexus_local.exe
```

Pour distribuer l'exécutable seul, déployez les DLL Qt à côté :

```bat
"C:\Qt\6.12.1\msvc2022_64\bin\windeployqt.exe" build\Release\nexus_local.exe
```

### macOS

```bash
brew install cmake qt@6
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_PREFIX_PATH="$(brew --prefix qt@6)"
cmake --build build -j
./build/nexus_local.app
```

### Tests

```bash
cmake --build build --target nexus_core_tests
ctest --test-dir build --output-on-failure
# ou directement : ./build/nexus_core_tests
```

Les tests couvrent le JSON (aller-retour, accents, guillemets, fichier corrompu),
le dédoublonnage, le scan de dossiers (récursif, bit exécutable, dossiers ignorés),
les statistiques, les formats d'affichage et un vrai lancement de processus
(`sleep` sous Linux, suivi jusqu'à la fin).

---

## Utilisation

- **Ajouter un jeu** : bouton « + AJOUTER UN JEU » (ou carte « + ») → choisissez
  l'exécutable (`.exe`, `.bat`, binaire Linux, script…), réglez arguments,
  dossier de travail, jaquette, catégorie/tags, favori.
- **Scanner un dossier** : détection automatique des exécutables (récursive par
  défaut), liste à cocher avant ajout. Idéal pour une bibliothèque Steam/Epic/GOG.
- **Lancer** : bouton « LANCER LE JEU », bouton des cartes, double-clic sur une
  carte, ou menu clic droit (Lancer / Dossier / Favori / Configurer).
- **Suivi** : badge « En cours... » pendant que le jeu tourne ; à sa fermeture,
  le temps de session est ajouté au temps de jeu total et la date de dernier
  lancement est mise à jour (sauvegarde automatique).
- **Navigation** : Ma Bibliothèque, Favoris, Catégories/Tags (filtres en pastilles,
  catégories + `#tags`), Récents (triés par dernier lancement), recherche instantanée
  par nom ou exécutable.
- **Configurer / supprimer** : bouton « Configurer l'exécutable » du héros
  (suppression incluse dans le dialogue ; le fichier du jeu n'est jamais touché).
- **Panneau droit** : dossiers par défaut/secondaire, activité récente cliquable,
  raccourcis (plein écran, gestionnaire des tâches système, dossier captures).
- **Paramètres** (⚙ ou « Paramètres système ») : dossiers locaux, scan récursif,
  dossier de données.

### Animations et consommation de ressources

L'interface est animée **uniquement sur événement**, pour rester quasi
inactive au repos :

- fondu en cascade des cartes à l'ouverture d'une vue (12 cartes max,
  180 ms, coupé pendant la frappe de recherche) ;
- zoom optique de la jaquette au survol (échange de pixmaps en cache,
  aucun timer) ;
- court fondu de la jaquette du héros à chaque changement de sélection,
  fondu d'ouverture au démarrage ;
- barre de progression indéterminée dans la barre de statut, visible
  uniquement quand un jeu tourne.

Au repos, le seul réveil périodique est le timer **1 Hz** qui rafraîchit
les badges d'état des processus. Les effets d'animation sont retirés dès
la fin (aucun `QGraphicsEffect` permanent, aucun rendu continu), et les
jaquettes sont mises en cache (`QPixmapCache`) pour ne pas être
re-décodées à chaque reconstruction de la grille.

### Où vivent les données ?

| OS | Emplacement par défaut |
|---|---|
| Windows | `%LOCALAPPDATA%\NexusLocal\NexusLocal\` |
| Linux | `~/.local/share/NexusLocal/` |
| macOS | `~/Library/Application Support/NexusLocal/` |

**Mode portable** : si un fichier `games.json` existe à côté de l'exécutable,
les données sont lues/écrites dans ce dossier (clé USB, dossier partagé…).
La variable d'environnement `NEXUS_LOCAL_DATA_DIR` force un dossier précis.

### Format de `games.json`

```json
{
  "version": 1,
  "games": [
    {
      "id": "3f8a…-uuid",
      "name": "Aetheria Chronicles",
      "executable": "D:\\Games\\Aetheria\\aetheria.exe",
      "working_dir": "D:\\Games\\Aetheria",
      "arguments": "-fullscreen",
      "cover": "D:\\Games\\Aetheria\\cover.png",
      "category": "RPG",
      "tags": ["solo", "histoire"],
      "favorite": true,
      "play_time_seconds": 173520,
      "last_played": "2026-12-29T19:41:00Z",
      "date_added": "2026-12-01T10:00:00Z"
    }
  ]
}
```

`settings.json` contient `default_folder`, `secondary_folder`,
`screenshots_folder` et `recursive_scan`.

---

## Limites connues du MVP

- **Lanceurs tiers (Steam/Epic/…) :** si l'exécutable configuré est un lanceur
  qui démarre le jeu puis se ferme, le temps suivi sera celui du lanceur.
  Configurez plutôt l'exécutable direct du jeu pour un suivi fidèle.
- **Raccourcis `.lnk` Windows :** pointez directement le `.exe` cible
  (les `.lnk` ne sont pas résolus automatiquement).
- **Jaquettes :** aucun téléchargement (100 % local) — choisissez une image,
  sinon une jaquette générée (dégradé + initiales) est créée automatiquement.
- **Scan synchrone :** sur des volumes très volumineux le scan peut prendre
  quelques secondes (plafond de 5 000 résultats, dossiers système ignorés).
- **Grille reconstruite** à chaque filtre : parfaitement fluide pour une
  bibliothèque personnelle (centaines/milliers de jeux).

## Pistes d'évolution

Interface QML conservant `src/core/`, suivi des processus enfants (lanceurs),
détection des captures existantes, vignettes locales Steam (`appcache/librarycache`),
sauvegarde horodatée de `games.json`, tri avancé (nom, temps de jeu, taille).

## Licence

MIT — voir [LICENSE](LICENSE).
