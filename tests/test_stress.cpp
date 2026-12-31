#include <QtTest>

#include <QApplication>
#include <QElapsedTimer>
#include <QSignalSpy>

#include <random>

#include "core/board.h"
#include "core/engineclient.h"
#include "core/engineregistry.h"
#include "ui/mainwindow.h"

using namespace gomoku;

class StressTest : public QObject {
    Q_OBJECT

private slots:
    void engineVsEngine_data();
    void engineVsEngine();
    void randomHumanVsEngine_data();
    void randomHumanVsEngine();
    void rapidUndoRestartWhileThinking();
    void forbiddenScanPerformance();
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

static bool waitMove(EngineClient &client, QSignalSpy &spy, int timeoutMs, int *x, int *y)
{
    Q_UNUSED(client);
    if (spy.isEmpty() && !spy.wait(timeoutMs))
        return false;
    const QList<QVariant> args = spy.takeFirst();
    *x = args.at(0).toInt();
    *y = args.at(1).toInt();
    return true;
}

void StressTest::engineVsEngine_data()
{
    QTest::addColumn<QString>("blackName");
    QTest::addColumn<QString>("whiteName");
    QTest::addColumn<int>("rule");

    QTest::newRow("renju-hforbid-vs-yixin2018") << QStringLiteral("HForbid") << QStringLiteral("Yixin2018")
                                            << static_cast<int>(RuleSet::Renju);
    QTest::newRow("free-tito-vs-hgarden") << QStringLiteral("Tito") << QStringLiteral("HGarden")
                                          << static_cast<int>(RuleSet::FreeStyle);
}

void StressTest::engineVsEngine()
{
    QFETCH(QString, blackName);
    QFETCH(QString, whiteName);
    QFETCH(int, rule);
    const RuleSet ruleSet = static_cast<RuleSet>(rule);

    const QString blackExe = pickEngine(blackName);
    const QString whiteExe = pickEngine(whiteName);
    QVERIFY(!blackExe.isEmpty());
    QVERIFY(!whiteExe.isEmpty());

    EngineOptions ob;
    ob.exePath = blackExe;
    ob.rule = ruleSet;
    ob.engineIsBlack = true;
    ob.timeoutTurnMs = 300;
    EngineOptions ow = ob;
    ow.exePath = whiteExe;
    ow.engineIsBlack = false;

    EngineClient black;
    EngineClient white;
    black.setOptions(ob);
    white.setOptions(ow);
    QSignalSpy sb(&black, &EngineClient::moveReady);
    QSignalSpy sw(&white, &EngineClient::moveReady);

    Board board;
    QElapsedTimer timer;
    timer.start();
    bool blackFoul = false;

    QVERIFY(black.startNewGame());
    QVERIFY(white.startNewGame());

    int x = -1;
    int y = -1;
    QVERIFY2(waitMove(black, sb, 30000, &x, &y), "black first move timeout");
    QVERIFY2(board.isEmpty(x, y), "black first move illegal");
    board.place(x, y, Stone::Black);
    MoveResult r = judgeMove(board, x, y, ruleSet);

    while (!r.gameOver && board.moveCount() < 160) {
        white.playOpponentMove(x, y);
        QVERIFY2(waitMove(white, sw, 30000, &x, &y), "white move timeout");
        QVERIFY2(board.isEmpty(x, y), "white returned occupied cell");
        board.place(x, y, Stone::White);
        r = judgeMove(board, x, y, ruleSet);
        if (r.gameOver)
            break;

        black.playOpponentMove(x, y);
        QVERIFY2(waitMove(black, sb, 30000, &x, &y), "black move timeout");
        QVERIFY2(board.isEmpty(x, y), "black returned occupied cell");
        board.place(x, y, Stone::Black);
        r = judgeMove(board, x, y, ruleSet);
        if (ruleSet == RuleSet::Renju && r.forbidden) {
            blackFoul = true;
            qWarning() << "black engine played forbidden move at" << x << y << r.reason;
            for (int row = 0; row < 15; ++row) {
                QString line;
                for (int col = 0; col < 15; ++col) {
                    const Stone s = board.at(col, row);
                    line += s == Stone::Black ? 'X' : (s == Stone::White ? 'O' : '.');
                }
                qWarning().noquote() << line;
            }
        }
    }

    qInfo().noquote() << QStringLiteral("autoplay %1(B) vs %2(W) rule=%3 plies=%4 -> %5 (%6 ms)")
                             .arg(blackName, whiteName)
                             .arg(rule)
                             .arg(board.moveCount())
                             .arg(r.gameOver ? (r.winner == Stone::Black ? QStringLiteral("black wins")
                                                                         : QStringLiteral("white wins"))
                                             : QStringLiteral("unfinished"))
                             .arg(timer.elapsed());
    QVERIFY(board.moveCount() >= 5);
    if (ruleSet == RuleSet::Renju && blackFoul) {
        QVERIFY(r.gameOver);
        QVERIFY(r.winner == Stone::White);
    }
}

void StressTest::randomHumanVsEngine_data()
{
    QTest::addColumn<QString>("engine");
    QTest::addColumn<int>("rule");
    QTest::addColumn<int>("humanStone");

    QTest::newRow("tito-renju-black") << QStringLiteral("Tito") << static_cast<int>(RuleSet::Renju)
                                      << static_cast<int>(Stone::Black);
    QTest::newRow("hforbid-renju-white") << QStringLiteral("HForbid")
                                         << static_cast<int>(RuleSet::Renju)
                                         << static_cast<int>(Stone::White);
    QTest::newRow("yixin2018-free-black") << QStringLiteral("Yixin2018")
                                      << static_cast<int>(RuleSet::FreeStyle)
                                      << static_cast<int>(Stone::Black);
}

void StressTest::randomHumanVsEngine()
{
    QFETCH(QString, engine);
    QFETCH(int, rule);
    QFETCH(int, humanStone);
    const QString exe = pickEngine(engine);
    QVERIFY(!exe.isEmpty());

    MainWindow window;
    window.resize(1120, 800);
    window.show();

    GameSetup s;
    s.rule = static_cast<RuleSet>(rule);
    s.humanStone = static_cast<Stone>(humanStone);
    s.engineExe = exe;
    s.timeoutMs = 300;
    window.startGame(s);

    if (static_cast<Stone>(humanStone) == Stone::White) {
        QTRY_VERIFY_WITH_TIMEOUT(window.board().moveCount() >= 1 && !window.isThinking(), 30000);
        QVERIFY(!window.isGameOver());
    }

    std::mt19937 rng(20261231u + static_cast<unsigned>(rule) * 7u + static_cast<unsigned>(humanStone));
    QElapsedTimer timer;
    timer.start();

    int humanMoves = 0;
    const int maxHumanMoves = 28;
    while (!window.isGameOver() && humanMoves < maxHumanMoves) {
        if (window.isThinking()) {
            QTest::qWait(50);
            continue;
        }
        const Board &b = window.board();
        const int n = b.size();
        QVector<QPoint> candidates;
        for (int y = 0; y < n; ++y) {
            for (int x = 0; x < n; ++x) {
                if (!b.isEmpty(x, y))
                    continue;
                bool closeToStone = (b.moveCount() == 0) && (x == 7 && y == 7);
                for (int dy = -2; dy <= 2 && !closeToStone; ++dy) {
                    for (int dx = -2; dx <= 2 && !closeToStone; ++dx) {
                        const int nx = x + dx;
                        const int ny = y + dy;
                        if (b.inBounds(nx, ny) && !b.isEmpty(nx, ny))
                            closeToStone = true;
                    }
                }
                if (!closeToStone)
                    continue;
                if (static_cast<Stone>(humanStone) == Stone::Black
                    && static_cast<RuleSet>(rule) == RuleSet::Renju) {
                    Board probe = b;
                    probe.place(x, y, Stone::Black);
                    if (isForbiddenBlackMove(probe, x, y))
                        continue;
                }
                candidates.push_back(QPoint(x, y));
            }
        }
        QVERIFY(!candidates.isEmpty());
        const QPoint pick = candidates[rng() % static_cast<unsigned>(candidates.size())];
        const int before = b.moveCount();
        QVERIFY(window.playHumanMove(pick.x(), pick.y()));
        ++humanMoves;

        QTRY_VERIFY_WITH_TIMEOUT(window.isGameOver()
                                     || (window.board().moveCount() >= before + 2 && !window.isThinking()),
                                 30000);

        const auto &h = window.board().history();
        for (size_t i = 0; i < h.size(); ++i)
            QCOMPARE(h[i].stone, (i % 2 == 0) ? Stone::Black : Stone::White);
    }

    qInfo().noquote() << QStringLiteral("random game %1 rule=%2 human=%3 plies=%4 over=%5 (%6 ms)")
                             .arg(engine)
                             .arg(rule)
                             .arg(humanStone)
                             .arg(window.board().moveCount())
                             .arg(window.isGameOver() ? QStringLiteral("yes") : QStringLiteral("no"))
                             .arg(timer.elapsed());
    QVERIFY(window.board().moveCount() >= 2);
}

void StressTest::rapidUndoRestartWhileThinking()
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

    for (int i = 0; i < 14; ++i) {
        window.startGame(s);
        QVERIFY(window.playHumanMove(7 + (i % 3), 7 + (i % 2)));
        QTest::qWait(10 + (i % 5) * 15);
        if (i % 2 == 0)
            window.undoLastMove();
        else
            window.restartNow();
        QCOMPARE(window.board().moveCount(), 0);
        QVERIFY(!window.isThinking());
        QVERIFY(!window.isGameOver());
    }

    window.startGame(s);
    QVERIFY(window.playHumanMove(7, 7));
    QTRY_VERIFY_WITH_TIMEOUT(window.board().moveCount() == 2, 30000);
    QVERIFY(!window.isThinking());
}

void StressTest::forbiddenScanPerformance()
{
    Board b;
    const struct {
        int x;
        int y;
        Stone s;
    } stones[] = {
        {7, 7, Stone::Black}, {7, 8, Stone::White}, {8, 8, Stone::Black}, {6, 8, Stone::White},
        {8, 7, Stone::Black}, {6, 7, Stone::White}, {9, 7, Stone::Black}, {5, 7, Stone::White},
        {8, 6, Stone::Black}, {6, 6, Stone::White}, {9, 9, Stone::Black}, {5, 9, Stone::White},
        {10, 8, Stone::Black}, {6, 9, Stone::White}, {7, 6, Stone::Black}, {8, 9, Stone::White},
        {9, 6, Stone::Black}, {5, 8, Stone::White},
    };
    for (const auto &st : stones)
        b.place(st.x, st.y, st.s);

    QElapsedTimer timer;
    timer.start();
    int forbiddenCount = 0;
    const int iterations = 10;
    for (int iter = 0; iter < iterations; ++iter) {
        Board probe = b;
        int cnt = 0;
        for (int y = 0; y < b.size(); ++y) {
            for (int x = 0; x < b.size(); ++x) {
                if (!b.isEmpty(x, y))
                    continue;
                probe.place(x, y, Stone::Black);
                if (isForbiddenBlackMove(probe, x, y))
                    ++cnt;
                probe.pop();
            }
        }
        forbiddenCount = cnt;
    }
    const double avgMs = timer.elapsed() / static_cast<double>(iterations);
    qInfo().noquote() << QStringLiteral("forbidden scan: avg %1 ms per full board, forbidden=%2")
                             .arg(avgMs, 0, 'f', 1)
                             .arg(forbiddenCount);
    QVERIFY(avgMs < 200.0);
}

QTEST_MAIN(StressTest)
#include "test_stress.moc"


