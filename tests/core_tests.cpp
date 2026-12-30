// Tests du cœur de NEXUS LOCAL (sans interface graphique).
// Petite harnais maison : aucun Q_OBJECT ni moc requis.
// Code de sortie != 0 si au moins un test échoue.

#include "core/app_settings.h"
#include "core/folder_scanner.h"
#include "core/format_utils.h"
#include "core/game_entry.h"
#include "core/library_stats.h"
#include "core/library_store.h"
#include "core/process_launcher.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>

#include <iostream>

using namespace nexus;

namespace {

int g_failures = 0;
int g_checks = 0;

void check(bool condition, const char* message)
{
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::cerr << "FAIL: " << message << '\n';
    } else {
        std::cout << "ok:   " << message << '\n';
    }
}

bool writeFile(const QString& path, const QByteArray& content = "x", bool executable = false)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }
    file.write(content);
    file.close();
    if (executable) {
        QFile::setPermissions(path,
                              QFileDevice::Permissions(QFileDevice::ExeOwner
                                                       | QFileDevice::ExeUser
                                                       | QFileDevice::ReadOwner
                                                       | QFileDevice::WriteOwner));
    }
    return true;
}

void testStoreRoundTrip(const QString& baseDir)
{
    const QString path = QDir(baseDir).filePath(QStringLiteral("games.json"));
    LibraryStore store(path);
    check(store.count() == 0, "store starts empty");

    QString error;
    check(store.load(&error), "load of missing file succeeds (empty library)");

    GameEntry game;
    game.name = QStringLiteral("Café \"Quest\" — édition accents");
    game.executablePath = QDir(baseDir).filePath(QStringLiteral("cafe/quest.exe"));
    game.workingDir = QDir(baseDir).filePath(QStringLiteral("cafe"));
    game.arguments = QStringLiteral("-dx11 \"Grand écran\"");
    game.coverPath = QDir(baseDir).filePath(QStringLiteral("cafe/cover.png"));
    game.category = QStringLiteral("RPG");
    game.tags = {QStringLiteral("auteur"), QStringLiteral("solo")};
    game.favorite = true;
    game.playTimeSeconds = 7500;
    game.lastPlayed = QDateTime(QDate(2026, 6, 12), QTime(21, 3), QTimeZone::utc());

    const QString id = store.add(game);
    check(!id.isEmpty(), "add returns generated id");
    check(store.add(game).isEmpty(), "add duplicate executable is rejected");

    GameEntry second;
    second.name = QStringLiteral("Beta");
    second.executablePath = QDir(baseDir).filePath(QStringLiteral("beta/beta"));
    second.category = QStringLiteral("FPS");
    second.tags = {QStringLiteral("solo")};
    check(!store.add(second).isEmpty(), "add second game");

    check(store.save(&error), "save succeeds");
    check(QFileInfo::exists(path), "games.json created");

    LibraryStore loaded(path);
    check(loaded.load(&error), "reload succeeds");
    check(loaded.count() == 2, "reload finds 2 games");
    const GameEntry* roundTrip = loaded.findById(id);
    check(roundTrip != nullptr, "findById after reload");
    if (roundTrip != nullptr) {
        check(roundTrip->name == game.name, "name with quotes/accents round-trips");
        check(roundTrip->arguments == game.arguments, "arguments round-trip");
        check(roundTrip->favorite, "favorite round-trips");
        check(roundTrip->playTimeSeconds == 7500, "play time round-trips");
        check(roundTrip->tags == game.tags, "tags round-trip");
        check(roundTrip->lastPlayed.isValid(), "lastPlayed parsed");
        check(roundTrip->lastPlayed == game.lastPlayed, "lastPlayed round-trips");
    }
    check(loaded.findByExecutable(second.executablePath) != nullptr,
          "findByExecutable works");
    check(loaded.categories() == QStringList({QStringLiteral("FPS"), QStringLiteral("RPG")}),
          "categories sorted & unique");
    check(loaded.allTags() == QStringList({QStringLiteral("auteur"), QStringLiteral("solo")}),
          "tags sorted & unique");

    check(loaded.addPlayTime(id, 60), "addPlayTime");
    check(loaded.findById(id)->playTimeSeconds == 7560, "play time accumulated");
    const QDateTime now = QDateTime::currentDateTimeUtc();
    check(loaded.touchPlayed(id, now), "touchPlayed");
    check(loaded.removeById(id), "removeById");
    check(loaded.count() == 1, "count after removal");
    check(!loaded.removeById(QStringLiteral("missing")), "remove missing id fails");
}

void testCorruptFile(const QString& baseDir)
{
    const QString path = QDir(baseDir).filePath(QStringLiteral("broken.json"));
    writeFile(path, "{not json", false);
    LibraryStore store(path);
    QString error;
    check(!store.load(&error), "corrupt JSON load fails");
    check(store.count() == 0, "corrupt load leaves empty library");
    QFile file(path);
    check(file.open(QIODevice::ReadOnly | QIODevice::Text), "corrupt file still readable");
    check(file.readAll() == "{not json", "corrupt file is left untouched");
}

void testSettings(const QString& baseDir)
{
    const QString path = QDir(baseDir).filePath(QStringLiteral("settings.json"));
    AppSettings settings;
    settings.defaultScanFolder = QStringLiteral("/games");
    settings.secondaryFolder = QStringLiteral("/steam");
    settings.screenshotsFolder = QStringLiteral("/shots");
    settings.recursiveScan = false;
    QString error;
    check(settings.save(path, &error), "settings save");
    const AppSettings loaded = AppSettings::load(path);
    check(loaded.defaultScanFolder == settings.defaultScanFolder, "settings default folder");
    check(!loaded.recursiveScan, "settings recursive flag");
    const AppSettings missing = AppSettings::load(QDir(baseDir).filePath(QStringLiteral("nope.json")));
    check(missing.recursiveScan, "missing settings -> defaults");
}

void testScanner(const QString& baseDir)
{
    const QString root = QDir(baseDir).filePath(QStringLiteral("scanroot"));
    writeFile(QDir(root).filePath(QStringLiteral("game1/run.exe")), "x", true);
    writeFile(QDir(root).filePath(QStringLiteral("game1/readme.txt")), "x", false);
    writeFile(QDir(root).filePath(QStringLiteral("sub/deep/game2")), "x", true);
    writeFile(QDir(root).filePath(QStringLiteral(".git/hidden.exe")), "x", true);

#if defined(Q_OS_WIN)
    // Sous Windows, l'exécutabilité se déduit de l'extension (.exe/.bat/.cmd/.com)
    // et non d'un bit exécutable : on teste les options de la plateforme.
    writeFile(QDir(root).filePath(QStringLiteral("tool.cmd")), "x", true);
    writeFile(QDir(root).filePath(QStringLiteral("noexec.sh")), "x", false);
    writeFile(QDir(root).filePath(QStringLiteral("sub/deep/game2.exe")), "x", true);

    ScanOptions options = platformScanOptions(true);
    check(scanFolder(root, options).size() == 3,
          "recursive scan finds exe/cmd (skips .git, non-executables)");

    options.recursive = false;
    check(scanFolder(root, options).size() == 1, "flat scan only finds root tool.cmd");

    options.recursive = true;
    options.maxResults = 2;
    check(scanFolder(root, options).size() == 2, "maxResults cap respected");
#else
    writeFile(QDir(root).filePath(QStringLiteral("tool.sh")), "x", true);
    writeFile(QDir(root).filePath(QStringLiteral("noexec.sh")), "x", false);

    ScanOptions options;
    options.extensions = {QStringLiteral(".exe"), QStringLiteral(".sh")};
    options.allowExtensionlessExecutables = true; // Binaire Linux sans extension ("game2")
    options.checkExecutableBit = true;
    options.recursive = true;
    options.skipHidden = true;

    const QVector<DiscoveredGame> recursive = scanFolder(root, options);
    check(recursive.size() == 3, "recursive scan finds exe + scripts (skips .git, non-exec)");

    options.recursive = false;
    const QVector<DiscoveredGame> flat = scanFolder(root, options);
    check(flat.size() == 1, "flat scan only finds root tool.sh");

    options.recursive = true;
    options.maxResults = 2;
    check(scanFolder(root, options).size() == 2, "maxResults cap respected");
#endif

    check(scanFolder(QDir(baseDir).filePath(QStringLiteral("missing-dir")), options).isEmpty(),
          "scan of missing dir is empty");
}

void testStatsAndFormats(const QString& baseDir)
{
    GameEntry a;
    a.executablePath = QDir(baseDir).filePath(QStringLiteral("a.exe"));
    writeFile(a.executablePath, QByteArray(2048, 'x'));
    a.favorite = true;
    a.playTimeSeconds = 3600;
    GameEntry b;
    b.executablePath = QDir(baseDir).filePath(QStringLiteral("missing.exe"));
    b.playTimeSeconds = 60;

    const LibraryStats stats = computeStats({a, b}, baseDir);
    check(stats.gameCount == 2, "stats gameCount");
    check(stats.favoriteCount == 1, "stats favoriteCount");
    check(stats.totalPlayTimeSeconds == 3660, "stats total play time");
    check(stats.knownExecutablesBytes == 2048, "stats known exe bytes (missing ignored)");
    check(stats.diskTotalBytes > 0, "stats disk total");
    check(stats.diskFreeBytes <= stats.diskTotalBytes, "stats disk free <= total");

    check(formatDuration(0) == QStringLiteral("0 min"), "formatDuration 0");
    check(formatDuration(2700) == QStringLiteral("45 min"), "formatDuration 45 min");
    check(formatDuration(7500) == QStringLiteral("2 h 05 min"), "formatDuration 2h05");
    check(formatBytes(512) == QStringLiteral("512 o"), "formatBytes o");
    check(formatBytes(1536) == QStringLiteral("1,5 Ko"), "formatBytes Ko");
    check(formatDateTime(QDateTime()) == QStringLiteral("Jamais"), "formatDateTime invalid");
    check(formatTimeAgo(QDateTime()) == QStringLiteral("jamais"), "formatTimeAgo invalid");
}

void testArgumentsSplit()
{
    const QStringList args = QProcess::splitCommand(QStringLiteral("-dx11 \"grand écran\""));
    check(args.size() == 2 && args.at(1) == QStringLiteral("grand écran"),
          "splitCommand respects quoted arguments");
}

void testPidAlive()
{
    check(isPidAlive(QCoreApplication::applicationPid()), "own pid is alive");
    check(!isPidAlive(0), "pid 0 is not alive");
#if !defined(Q_OS_WIN)
    check(!isPidAlive(999999999), "implausible pid is not alive");
#endif
}

#ifndef Q_OS_WIN
void testLauncherIntegration()
{
    QString sleepPath = QStringLiteral("/bin/sleep");
    if (!QFileInfo::exists(sleepPath)) {
        sleepPath = QStringLiteral("/usr/bin/sleep");
    }
    if (!QFileInfo::exists(sleepPath)) {
        std::cout << "skip: sleep binary not found\n";
        return;
    }

    ProcessLauncher launcher;
    launcher.setPollIntervalMs(50);

    bool finished = false;
    qint64 elapsed = -1;
    QEventLoop loop;
    launcher.onFinished = [&](const QString& id, qint64 seconds) {
        if (id == QStringLiteral("sleep-game")) {
            finished = true;
            elapsed = seconds;
            loop.quit();
        }
    };

    GameEntry game;
    game.id = QStringLiteral("sleep-game");
    game.name = QStringLiteral("Sleep");
    game.executablePath = sleepPath;
    game.arguments = QStringLiteral("1");

    QString error;
    check(launcher.launch(game, &error), "launcher starts sleep");
    check(launcher.isRunning(game.id), "launcher reports running");
    check(!launcher.launch(game, &error), "launcher refuses duplicate launch");

    QTimer::singleShot(8000, &loop, &QEventLoop::quit);
    loop.exec();

    check(finished, "onFinished callback fired");
    check(elapsed >= 1, "elapsed time measured (>= 1s)");
    check(!launcher.isRunning(game.id), "launcher no longer running after exit");
}
#endif

} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    QTemporaryDir tempDir;
    if (!tempDir.isValid()) {
        std::cerr << "Cannot create temporary directory\n";
        return 2;
    }
    const QString base = tempDir.path();

    testStoreRoundTrip(base);
    testCorruptFile(base);
    testSettings(base);
    testScanner(base);
    testStatsAndFormats(base);
    testArgumentsSplit();
    testPidAlive();
#ifndef Q_OS_WIN
    testLauncherIntegration();
#endif

    std::cout << "\n" << (g_checks - g_failures) << "/" << g_checks << " checks passed\n";
    return g_failures == 0 ? 0 : 1;
}
