#pragma once

#include "game_entry.h"

#include <QDateTime>
#include <QMap>
#include <QObject>
#include <QTimer>

#include <functional>

namespace windofy {

// Vérifie si un processus suivi par son PID est encore vivant
// (Windows : OpenProcess, POSIX : kill(pid, 0)). Retourne false si pid <= 0.
bool isPidAlive(qint64 pid);

struct RunningProcess {
    QString gameId;
    qint64 pid = 0;
    QDateTime startedAt;
};

// ---------------------------------------------------------------------------
// Lancement détaché des jeux + suivi de l'activité.
//
// Le processus est lancé avec QProcess::startDetached() : l'interface ne
// bloque jamais et le jeu survit à la fermeture éventuelle du launcher
// (le temps de jeu de la session en cours est alors perdu, à charge pour
// l'appelant de sauvegarder au callback onFinished).
//
// Un QTimer interroge périodiquement les PID suivis ; la fin d'un jeu
// déclenche onFinished(gameId, secondesÉcoulées).
//
// Particularités gérées :
//   - arguments : découpage respectant les guillemets (QProcess::splitCommand)
//   - .bat / .cmd sous Windows : lancés via cmd.exe /c
//   - .app sous macOS : lancés via /usr/bin/open -a
// ---------------------------------------------------------------------------
class ProcessLauncher : public QObject {
public:
    explicit ProcessLauncher(QObject* parent = nullptr);

    // Callbacks (pas de signaux Qt : cette classe n'a pas besoin de moc).
    std::function<void(const QString& gameId)> onStarted;
    std::function<void(const QString& gameId, qint64 elapsedSeconds)> onFinished;

    // Lance le jeu. Retourne false si déjà en cours ou si le démarrage échoue
    // (dans ce cas *errorMessage décrit le problème).
    bool launch(const GameEntry& game, QString* errorMessage = nullptr);

    bool isRunning(const QString& gameId) const;
    QVector<RunningProcess> runningProcesses() const;
    int runningCount() const { return running_.size(); }

    void setPollIntervalMs(int ms) { pollIntervalMs_ = ms; }

private:
    void poll();

    QTimer timer_;
    QMap<QString, RunningProcess> running_;
    int pollIntervalMs_ = 1000;
};

} // namespace windofy
