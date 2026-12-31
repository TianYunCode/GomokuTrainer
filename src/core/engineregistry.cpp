#include "core/engineregistry.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QStringList>

namespace gomoku {

namespace {

QString prettyName(const QString &folderName, const QString &exeBaseName)
{
    const QString key = folderName.toLower();
    QString name;
    if (key == QStringLiteral("rapfi"))
        name = QStringLiteral("Rapfi（推荐）");
    else if (key == QStringLiteral("yixin2018"))
        name = QStringLiteral("Yixin2018");
    else if (key == QStringLiteral("tito2014"))
        name = QStringLiteral("Tito2014");
    else if (key == QStringLiteral("tito2010"))
        name = QStringLiteral("Tito2010");
    else if (key == QStringLiteral("pela2023"))
        name = QStringLiteral("Pela2023");
    else if (key == QStringLiteral("pentazen2021"))
        name = QStringLiteral("PentaZen2021");
    else if (key == QStringLiteral("hewer12"))
        name = QStringLiteral("Hewer12");
    else if (key == QStringLiteral("renjusolver"))
        name = QStringLiteral("RenjuSolver");
    else
        name = folderName;

    if (name.isEmpty())
        name = exeBaseName;
    name.replace(QLatin1Char('('), QChar(0xFF08));
    name.replace(QLatin1Char(')'), QChar(0xFF09));
    return name;
}

int priorityOf(const QString &name)
{
    if (name.startsWith(QStringLiteral("Rapfi"), Qt::CaseInsensitive))
        return 0;
    if (name.startsWith(QStringLiteral("Yixin2018"), Qt::CaseInsensitive))
        return 1;
    if (name.startsWith(QStringLiteral("Tito2014"), Qt::CaseInsensitive))
        return 2;
    if (name.startsWith(QStringLiteral("Tito2010"), Qt::CaseInsensitive))
        return 3;
    if (name.startsWith(QStringLiteral("HForbid"), Qt::CaseInsensitive))
        return 4;
    if (name.startsWith(QStringLiteral("PentaZen"), Qt::CaseInsensitive))
        return 5;
    if (name.startsWith(QStringLiteral("Pela2023"), Qt::CaseInsensitive))
        return 6;
    if (name.startsWith(QStringLiteral("Hewer"), Qt::CaseInsensitive))
        return 7;
    if (name.startsWith(QStringLiteral("HGarden"), Qt::CaseInsensitive))
        return 8;
    if (name.startsWith(QStringLiteral("RenjuSolver"), Qt::CaseInsensitive))
        return 9;
    return 100;
}

} // namespace

QString EngineRegistry::defaultEngineDir()
{
    const QString env = qEnvironmentVariable("GOMOKU_ENGINE_DIR");
    if (!env.isEmpty() && QDir(env).exists())
        return QDir::cleanPath(env);

    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates{
        appDir + QStringLiteral("/AIEngine"),
        appDir + QStringLiteral("/../AIEngine"),
        appDir + QStringLiteral("/../../outputs/GomokuTrainer/AIEngine"),
    };
    for (const QString &path : candidates) {
        const QString cleaned = QDir::cleanPath(path);
        if (QDir(cleaned).exists())
            return cleaned;
    }
    return QString();
}

QVector<EngineEntry> EngineRegistry::scan(const QString &dir)
{
    QVector<EngineEntry> result;
    if (dir.isEmpty())
        return result;

    QDir root(dir);
    if (!root.exists())
        return result;

    QDirIterator it(dir, QStringList{QStringLiteral("pbrain-*.exe")}, QDir::Files,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = QDir::cleanPath(it.next());
        const QFileInfo fi(path);
        QString folderName = fi.dir().dirName();

        EngineEntry entry;
        entry.exePath = path;
        entry.folder = fi.absolutePath();
        entry.name = prettyName(folderName, fi.completeBaseName());
        result.push_back(entry);
    }

    std::sort(result.begin(), result.end(), [](const EngineEntry &a, const EngineEntry &b) {
        const int pa = priorityOf(a.name);
        const int pb = priorityOf(b.name);
        if (pa != pb)
            return pa < pb;
        return a.name.localeAwareCompare(b.name) < 0;
    });
    return result;
}

QString EngineRegistry::displayNameFor(const QString &exePath)
{
    const QFileInfo fi(exePath);
    return prettyName(fi.dir().dirName(), fi.completeBaseName());
}

} // namespace gomoku
