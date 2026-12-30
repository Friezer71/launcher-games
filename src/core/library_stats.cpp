#include "library_stats.h"

#include <QFileInfo>
#include <QStorageInfo>

namespace windofy {

LibraryStats computeStats(const QVector<GameEntry>& games, const QString& diskRootPath)
{
    LibraryStats stats;
    stats.gameCount = games.size();
    for (const GameEntry& g : games) {
        if (g.favorite) {
            ++stats.favoriteCount;
        }
        stats.totalPlayTimeSeconds += qMax<qint64>(0, g.playTimeSeconds);
        const QFileInfo info(g.executablePath);
        if (info.isFile()) {
            stats.knownExecutablesBytes += static_cast<quint64>(info.size());
        }
    }

    if (!diskRootPath.isEmpty()) {
        const QStorageInfo storage(diskRootPath);
        if (storage.isValid() && storage.isReady()) {
            stats.diskTotalBytes = static_cast<quint64>(storage.bytesTotal());
            stats.diskFreeBytes = static_cast<quint64>(storage.bytesFree());
        }
    }
    return stats;
}

} // namespace windofy
