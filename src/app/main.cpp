#include "core/data_paths.h"
#include "launcher_window.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QStyleFactory>

namespace {

// Icône dessinée en code (dégradé cyan/bleu + « N ») : aucun asset externe.
QIcon makeAppIcon()
{
    QPixmap pixmap(128, 128);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    QLinearGradient gradient(0, 0, 128, 128);
    gradient.setColorAt(0, QColor(QStringLiteral("#22d3ee")));
    gradient.setColorAt(1, QColor(QStringLiteral("#2563eb")));
    painter.setBrush(gradient);
    painter.setPen(Qt::NoPen);
    painter.drawRoundedRect(4, 4, 120, 120, 26, 26);
    QFont font(QStringLiteral("Sans"));
    font.setPointSize(64);
    font.setBold(true);
    painter.setFont(font);
    painter.setPen(Qt::white);
    painter.drawText(pixmap.rect(), Qt::AlignCenter, QStringLiteral("N"));
    return QIcon(pixmap);
}

// Feuille de style embarquée (:style.qss), avec repli sur le dossier
// assets/ à côté de l'exécutable (utile en développement sans rcc).
QString loadStyleSheet(QApplication& app)
{
    QFile resource(QStringLiteral(":/style.qss"));
    if (resource.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString::fromUtf8(resource.readAll());
    }
    const QString sibling = QDir(QCoreApplication::applicationDirPath())
                                .filePath(QStringLiteral("assets/style.qss"));
    QFile file(sibling);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString::fromUtf8(file.readAll());
    }
    Q_UNUSED(app);
    return QString();
}

} // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("NexusLocal"));
    app.setApplicationName(QStringLiteral("NexusLocal"));
    app.setApplicationDisplayName(QStringLiteral("NEXUS LOCAL"));
#ifdef NEXUS_LOCAL_VERSION
    app.setApplicationVersion(QStringLiteral(NEXUS_LOCAL_VERSION));
#endif
    app.setWindowIcon(makeAppIcon());

    // Fusion + QSS : rendu sombre cohérent sur Windows, Linux et macOS.
    if (QStyleFactory::keys().contains(QStringLiteral("Fusion"), Qt::CaseInsensitive)) {
        app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    }
    app.setStyleSheet(loadStyleSheet(app));

    nexus::LauncherWindow window(nexus::gamesJsonPath(), nexus::settingsJsonPath());
    window.show();
    return app.exec();
}
