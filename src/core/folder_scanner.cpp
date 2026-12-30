#include "folder_scanner.h"

#include <QDir>
#include <QFileInfo>
#include <QSet>

#include <algorithm>
#include <utility>

namespace windofy {

QStringList platformExecutableExtensions()
{
#if defined(Q_OS_WIN)
    return {QStringLiteral(".exe"), QStringLiteral(".bat"),
            QStringLiteral(".cmd"), QStringLiteral(".com")};
#elif defined(Q_OS_MACOS)
    return {QStringLiteral(".app")};
#else // Linux et autres Unix
    return {QStringLiteral(".sh"), QStringLiteral(".elf")};
#endif
}

bool platformCheckExecutableBit()
{
#if defined(Q_OS_WIN)
    return false;
#else
    return true;
#endif
}

bool platformIncludeAppBundles()
{
#if defined(Q_OS_MACOS)
    return true;
#else
    return false;
#endif
}

ScanOptions platformScanOptions(bool recursive)
{
    ScanOptions options;
    options.extensions = platformExecutableExtensions();
    options.checkExecutableBit = platformCheckExecutableBit();
    options.includeAppBundles = platformIncludeAppBundles();
#if !defined(Q_OS_WIN)
    // Sous Linux/macOS, les binaires de jeux n'ont souvent aucune extension.
    options.allowExtensionlessExecutables = options.checkExecutableBit;
#endif
    options.recursive = recursive;
    return options;
}

namespace {

// Dossiers jamais descendus pendant un scan, quelle que soit la plateforme.
const QSet<QString>& skippedDirectoryNames()
{
    static const QSet<QString> names = {
        QStringLiteral(".git"), QStringLiteral(".svn"), QStringLiteral(".hg"),
        QStringLiteral("node_modules"), QStringLiteral("__pycache__"),
        QStringLiteral("$RECYCLE.BIN"), QStringLiteral("System Volume Information"),
        QStringLiteral(".Trash"), QStringLiteral(".cache"),
        QStringLiteral("vendor"), QStringLiteral(".venv"), QStringLiteral("venv"),
    };
    return names;
}

QString prettyName(const QFileInfo& info)
{
    QString base = info.completeBaseName();
    if (base.isEmpty()) {
        base = info.fileName();
    }
    return base;
}

bool hasWantedExtension(const QFileInfo& info, const QStringList& extensions)
{
    const QString suffix = QStringLiteral(".") + info.suffix();
    for (const QString& ext : extensions) {
        if (suffix.compare(ext, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

} // namespace

QVector<DiscoveredGame> scanFolder(const QString& rootPath, const ScanOptions& options)
{
    QVector<DiscoveredGame> results;
    const QDir root(rootPath);
    if (!root.exists()) {
        return results;
    }

    // Pile (chemin, profondeur) : parcours en profondeur contrôlé.
    QVector<std::pair<QString, int>> stack;
    stack.append({root.absolutePath(), 0});

    while (!stack.isEmpty()) {
        const auto [dirPath, depth] = stack.takeLast();
        const QDir dir(dirPath);
        const QFileInfoList entries = dir.entryInfoList(
            QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System,
            QDir::Name);

        for (const QFileInfo& info : entries) {
            if (static_cast<int>(results.size()) >= options.maxResults) {
                std::sort(results.begin(), results.end(),
                          [](const DiscoveredGame& a, const DiscoveredGame& b) {
                              return a.exePath.compare(b.exePath, Qt::CaseInsensitive) < 0;
                          });
                return results;
            }

            const QString name = info.fileName();

            if (info.isDir()) {
                if (options.includeAppBundles && name.endsWith(QStringLiteral(".app"), Qt::CaseInsensitive)) {
                    DiscoveredGame game;
                    game.name = prettyName(info);
                    game.exePath = info.absoluteFilePath();
                    game.workingDir = info.absolutePath();
                    results.append(game);
                    continue; // Ne pas descendre dans le bundle.
                }
                if (skippedDirectoryNames().contains(name)) {
                    continue;
                }
                if (options.skipHidden && name.startsWith(QLatin1Char('.'))) {
                    continue;
                }
                if (options.recursive && depth < options.maxDepth) {
                    stack.append({info.absoluteFilePath(), depth + 1});
                }
                continue;
            }

            if (!info.isFile()) {
                continue;
            }
            if (options.skipHidden && name.startsWith(QLatin1Char('.'))) {
                continue;
            }
            const bool extensionlessExecutable = options.allowExtensionlessExecutables
                && info.suffix().isEmpty() && info.isExecutable();
            if (!extensionlessExecutable && !hasWantedExtension(info, options.extensions)) {
                continue;
            }
            if (options.checkExecutableBit && !info.isExecutable()) {
                continue;
            }

            DiscoveredGame game;
            game.name = prettyName(info);
            game.exePath = info.absoluteFilePath();
            game.workingDir = info.absolutePath();
            results.append(game);
        }
    }

    std::sort(results.begin(), results.end(),
              [](const DiscoveredGame& a, const DiscoveredGame& b) {
                  return a.exePath.compare(b.exePath, Qt::CaseInsensitive) < 0;
              });
    return results;
}

} // namespace windofy
