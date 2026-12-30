#include "process_launcher.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>

#if defined(Q_OS_WIN)
#    define WIN32_LEAN_AND_MEAN
#    define NOMINMAX
#    include <windows.h>
#else
#    include <cerrno>
#    include <csignal>
#    include <sys/types.h>
#endif

namespace windofy {

bool isPidAlive(qint64 pid)
{
    if (pid <= 0) {
        return false;
    }
#if defined(Q_OS_WIN)
    HANDLE handle = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE,
                                  static_cast<DWORD>(pid));
    if (handle == nullptr) {
        return false;
    }
    DWORD exitCode = 0;
    const BOOL ok = ::GetExitCodeProcess(handle, &exitCode);
    ::CloseHandle(handle);
    return ok && exitCode == STILL_ACTIVE;
#else
    if (::kill(static_cast<pid_t>(pid), 0) == 0) {
        return true;
    }
    return errno == EPERM; // Existe mais appartient à un autre utilisateur.
#endif
}

ProcessLauncher::ProcessLauncher(QObject* parent)
    : QObject(parent)
{
    connect(&timer_, &QTimer::timeout, this, [this]() { poll(); });
}

bool ProcessLauncher::launch(const GameEntry& game, QString* errorMessage)
{
    if (running_.contains(game.id)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral(u"« %1 » est déjà en cours d'exécution.")
                                .arg(game.name);
        }
        return false;
    }
    if (!QFileInfo::exists(game.executablePath)) {
        if (errorMessage) {
            *errorMessage = QStringLiteral(u"Exécutable introuvable :\n%1")
                                .arg(game.executablePath);
        }
        return false;
    }

    QString workDir = game.workingDir;
    if (workDir.isEmpty() || !QFileInfo(workDir).isDir()) {
        workDir = QFileInfo(game.executablePath).absolutePath();
    }

    const QStringList args = QProcess::splitCommand(game.arguments);
    QString program = game.executablePath;
    QStringList programArgs = args;

#if defined(Q_OS_WIN)
    const QString suffix = QFileInfo(program).suffix().toLower();
    if (suffix == QStringLiteral("bat") || suffix == QStringLiteral("cmd")) {
        // QProcess ne peut pas lancer directement un .bat/.cmd.
        programArgs = QStringList{QStringLiteral("/c"), program} + args;
        program = QStringLiteral("cmd.exe");
    }
#elif defined(Q_OS_MACOS)
    if (program.endsWith(QStringLiteral(".app"), Qt::CaseInsensitive)) {
        programArgs = QStringList{QStringLiteral("-a"), program, QStringLiteral("--args")} + args;
        program = QStringLiteral("/usr/bin/open");
    }
#endif

    qint64 pid = 0;
    const bool ok = QProcess::startDetached(program, programArgs, workDir, &pid);
    if (!ok || pid <= 0) {
        if (errorMessage) {
            *errorMessage = QStringLiteral(u"Impossible de lancer :\n%1\nVérifiez le chemin, "
                                           u"les arguments et les droits d'exécution.")
                                .arg(game.executablePath);
        }
        return false;
    }

    RunningProcess info;
    info.gameId = game.id;
    info.pid = pid;
    info.startedAt = QDateTime::currentDateTimeUtc();
    running_.insert(game.id, info);

    if (!timer_.isActive()) {
        timer_.start(pollIntervalMs_);
    }
    if (onStarted) {
        onStarted(game.id);
    }
    return true;
}

bool ProcessLauncher::isRunning(const QString& gameId) const
{
    return running_.contains(gameId);
}

QVector<RunningProcess> ProcessLauncher::runningProcesses() const
{
    return running_.values();
}

void ProcessLauncher::poll()
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const QStringList ids = running_.keys();
    for (const QString& id : ids) {
        const RunningProcess info = running_.value(id);
        if (!isPidAlive(info.pid)) {
            running_.remove(id);
            const qint64 elapsed = qMax<qint64>(0, info.startedAt.secsTo(now));
            if (onFinished) {
                onFinished(id, elapsed);
            }
        }
    }
    if (running_.isEmpty()) {
        timer_.stop();
    }
}

} // namespace windofy
