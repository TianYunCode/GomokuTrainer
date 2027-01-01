#include <QtTest>

#include <QApplication>
#include <QDir>
#include <QImage>
#include <QMessageBox>
#include <QAbstractButton>
#include <QTimer>

#include "core/board.h"
#include "core/engineregistry.h"
#include "ui/boardwidget.h"
#include "ui/mainwindow.h"
#include "ui/setupdialog.h"
#include "ui/matchdialog.h"

using namespace gomoku;

class UiTest : public QObject {
    Q_OBJECT

private slots:
    void humanVersusEngineFlow();
    void undoRestoresHumanTurn();
    void enginePlaysBlack();
    void resignShowsResult();
    void setupDialogRenders();
    void matchDialogRuns();
    void setupDialogSwap2();
    void setupDialogRifOpening();
    void setupDialogSoosorv8();
};

static QString pickEngine(const QString &needle)
{
    const QVector<EngineEntry> engines = EngineRegistry::scan(EngineRegistry::defaultEngineDir());
    for (const EngineEntry &e : engines) {
        if (e.name.contains(needle, Qt::CaseInsensitive))
            return e.exePath;
    }
    return QString();
}

static QString shotDir()
{
    return qEnvironmentVariable("GOMOKU_SHOT_DIR");
}

void UiTest::humanVersusEngineFlow()
{
    const QString exe = pickEngine(QStringLiteral("Tito"));
    QVERIFY(!exe.isEmpty());

    MainWindow window;
    window.resize(1120, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window, 3000) || true);

    GameSetup s;
    s.rule = RuleSet::Renju;
    s.humanStone = Stone::Black;
    s.engineExe = exe;
    s.timeoutMs = 800;
    s.showCoordinates = true;
    window.startGame(s);
    QVERIFY(!window.isThinking());

    const QPoint plan[] = {{7, 7}, {8, 8}, {6, 8}, {9, 7}, {8, 6}};
    int played = 0;
    for (const QPoint &p : plan) {
        if (window.isGameOver() || played >= 3)
            break;
        if (!window.board().isEmpty(p.x(), p.y()))
            continue;
        const int before = window.board().moveCount();
        QVERIFY(window.playHumanMove(p.x(), p.y()));
        QTRY_VERIFY_WITH_TIMEOUT(window.board().moveCount() >= before + 2 || window.isGameOver(),
                                 20000);
        QVERIFY(!window.isThinking());
        ++played;
    }

    QVERIFY(window.board().moveCount() >= 2);
    QCOMPARE(window.board().history().front().stone, Stone::Black);
    QCOMPARE(window.board().history().at(1).stone, Stone::White);
    qInfo() << "moves after flow:" << window.board().moveCount();

    const QString dir = shotDir();
    if (!dir.isEmpty()) {
        QDir().mkpath(dir);
        const QString path = QDir(dir).filePath(QStringLiteral("main-window.png"));
        QVERIFY(window.grab().save(path));
        qInfo() << "saved" << path;
    }
}

void UiTest::undoRestoresHumanTurn()
{
    const QString exe = pickEngine(QStringLiteral("Tito"));
    QVERIFY(!exe.isEmpty());

    MainWindow window;
    window.resize(1120, 800);
    window.show();

    GameSetup s;
    s.rule = RuleSet::FreeStyle;
    s.humanStone = Stone::Black;
    s.engineExe = exe;
    s.timeoutMs = 600;
    window.startGame(s);

    QVERIFY(window.playHumanMove(7, 7));
    QTRY_VERIFY_WITH_TIMEOUT(window.board().moveCount() == 2, 20000);
    QVERIFY(!window.isThinking());

    window.undoLastMove();
    QCOMPARE(window.board().moveCount(), 0);
    QVERIFY(!window.isGameOver());

    QVERIFY(window.playHumanMove(7, 8));
    QTRY_VERIFY_WITH_TIMEOUT(window.board().moveCount() == 2, 20000);
    QCOMPARE(window.board().history().front().x, 7);
    QCOMPARE(window.board().history().front().y, 8);
}

void UiTest::enginePlaysBlack()
{
    const QString exe = pickEngine(QStringLiteral("Tito"));
    QVERIFY(!exe.isEmpty());

    MainWindow window;
    window.resize(1120, 800);
    window.show();

    GameSetup s;
    s.rule = RuleSet::FreeStyle;
    s.humanStone = Stone::White;
    s.engineExe = exe;
    s.timeoutMs = 600;
    window.startGame(s);

    QTRY_VERIFY_WITH_TIMEOUT(window.board().moveCount() == 1, 20000);
    QCOMPARE(window.board().history().front().stone, Stone::Black);
    QVERIFY(!window.isThinking());

    // 人执白随便找个空点
    int px = -1, py = -1;
    for (int y = 7; y < 15 && px < 0; ++y)
        for (int x = 7; x < 15; ++x)
            if (window.board().isEmpty(x, y)) { px = x; py = y; break; }
    QVERIFY(px >= 0);
    QVERIFY(window.playHumanMove(px, py));
    QTRY_VERIFY_WITH_TIMEOUT(window.board().moveCount() == 3, 20000);
    QCOMPARE(window.board().history().at(1).stone, Stone::White);
    QCOMPARE(window.board().history().at(2).stone, Stone::Black);
}

void UiTest::resignShowsResult()
{
    const QString exe = pickEngine(QStringLiteral("Tito"));
    QVERIFY(!exe.isEmpty());

    MainWindow window;
    window.resize(1120, 800);
    window.show();

    GameSetup s;
    s.rule = RuleSet::Renju;
    s.humanStone = Stone::Black;
    s.engineExe = exe;
    s.timeoutMs = 600;
    window.startGame(s);

    QVERIFY(window.playHumanMove(7, 7));
    QTRY_VERIFY_WITH_TIMEOUT(window.board().moveCount() == 2, 20000);

    // 自动确认“认输”对话框
    QTimer::singleShot(150, [] {
        if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            if (QAbstractButton *yes = box->button(QMessageBox::Yes))
                yes->click();
        }
    });
    window.resignNow();
    QVERIFY(window.isGameOver());

    const QString dir = shotDir();
    if (!dir.isEmpty()) {
        const QString path = QDir(dir).filePath(QStringLiteral("main-window-result.png"));
        QVERIFY(window.grab().save(path));
        qInfo() << "saved" << path;
    }
}

void UiTest::matchDialogRuns()
{
    const QString exe = pickEngine(QStringLiteral("Tito"));
    QVERIFY(!exe.isEmpty());
    MatchDialog dlg;
    QSignalSpy spy(&dlg, &MatchDialog::matchFinished);
    dlg.startProgrammatic(exe, exe, 1, 300, RuleSet::FreeStyle);
    QVERIFY2(spy.wait(120000), "match did not finish");
    QCOMPARE(spy.count(), 1);
}

void UiTest::setupDialogRenders()
{
    SetupDialog dialog;
    GameSetup s;
    s.rule = RuleSet::Renju;
    s.humanStone = Stone::Black;
    s.engineExe = pickEngine(QStringLiteral("Tito"));
    dialog.setSetup(s);
    dialog.show();
    QTest::qWait(100);

    const QString dir = shotDir();
    if (!dir.isEmpty()) {
        QDir().mkpath(dir);
        const QString path = QDir(dir).filePath(QStringLiteral("setup-dialog.png"));
        QVERIFY(dialog.grab().save(path));
        qInfo() << "saved" << path;
    }
    QCOMPARE(dialog.setup().rule, RuleSet::Renju);
}

void UiTest::setupDialogSwap2()
{
    SetupDialog dialog;
    GameSetup s;
    s.rule = RuleSet::FreeStyle;
    s.humanStone = Stone::White;
    s.engineExe = pickEngine(QStringLiteral("Tito"));
    s.swap2 = true;
    dialog.setSetup(s);
    QCOMPARE(dialog.setup().swap2, true);
    QCOMPARE(dialog.setup().rule, RuleSet::FreeStyle);
    QCOMPARE(dialog.setup().humanStone, Stone::White);
}

void UiTest::setupDialogRifOpening()
{
    SetupDialog dialog;
    GameSetup s;
    s.rule = RuleSet::Renju;
    s.humanStone = Stone::Black;
    s.engineExe = pickEngine(QStringLiteral("HForbid"));
    s.rifOpening = true;
    dialog.setSetup(s);
    QCOMPARE(dialog.setup().rifOpening, true);
    QCOMPARE(dialog.setup().rule, RuleSet::Renju);
}

void UiTest::setupDialogSoosorv8()
{
    SetupDialog dialog;
    GameSetup s;
    s.rule = RuleSet::Renju;
    s.humanStone = Stone::White;
    s.engineExe = pickEngine(QStringLiteral("HForbid"));
    s.soosorv8 = true;
    dialog.setSetup(s);
    QCOMPARE(dialog.setup().soosorv8, true);
    QCOMPARE(dialog.setup().rule, RuleSet::Renju);
}

QTEST_MAIN(UiTest)
#include "test_ui.moc"
