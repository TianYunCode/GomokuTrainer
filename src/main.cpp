#include <QApplication>
#include <QCoreApplication>
#include <QIcon>
#include <QTimer>
#include <QSettings>
#include <QTranslator>

#include "core/engineregistry.h"
#include "ui/mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("GomokuTrainer"));
    QApplication::setOrganizationName(QStringLiteral("GomokuTrainer"));
    QApplication::setApplicationVersion(QStringLiteral("1.3.6"));
    // 便携模式：配置文件写在 exe 同目录的 GomokuTrainer 子目录
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                       QCoreApplication::applicationDirPath());
    app.setStyle(QStringLiteral("Fusion"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/app.ico")));

    QTranslator translator;
    if (QSettings().value(QStringLiteral("ui/language")).toString() == QStringLiteral("en")
        && translator.load(QStringLiteral(":/translations/gomoku_en.qm"))) {
        app.installTranslator(&translator);
    }

    gomoku::MainWindow window;

    // 后台自检：--smoke 时离屏跑一局并退出（用于验证打包完整性）
    if (app.arguments().contains(QStringLiteral("--smoke"))) {
        window.resize(1120, 800);
        window.show();
        QTimer::singleShot(200, &window, [&window] {
            gomoku::GameSetup s;
            const QVector<gomoku::EngineEntry> engines =
                gomoku::EngineRegistry::scan(gomoku::EngineRegistry::defaultEngineDir());
            if (!engines.isEmpty())
                s.engineExe = engines.front().exePath;
            s.timeoutMs = 800;
            window.startGame(s);
        });
        QTimer::singleShot(3500, &app, [] {
            qInfo("SMOKE_OK");
            QApplication::quit();
        });
        return app.exec();
    }

    window.show();
    window.showSetupAndStart();

    return app.exec();
}
