#include <QtTest>

#include <QSignalSpy>

#include "core/board.h"
#include "core/engineclient.h"
#include "core/engineregistry.h"

using namespace gomoku;

class EngineTest : public QObject {
    Q_OBJECT

private slots:
    void findEngines();
    void engineFirstMove();
    void engineRepliesToTurn();
    void engineBoardSync();
    void allEnginesReply_data();
    void allEnginesReply();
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

void EngineTest::findEngines()
{
    const QString dir = EngineRegistry::defaultEngineDir();
    QVERIFY2(!dir.isEmpty(), "找不到引擎目录");
    const QVector<EngineEntry> engines = EngineRegistry::scan(dir);
    qInfo() << "engine dir:" << dir << "count:" << engines.size();
    for (const EngineEntry &e : engines)
        qInfo() << "  " << e.name << e.exePath;
    QVERIFY(engines.size() >= 3);
}

void EngineTest::engineFirstMove()
{
    const QString exe = pickEngine(QStringLiteral("Tito"));
    QVERIFY(!exe.isEmpty());

    EngineClient client;
    EngineOptions opt;
    opt.exePath = exe;
    opt.rule = RuleSet::FreeStyle;
    opt.engineIsBlack = true;
    opt.timeoutTurnMs = 1000;
    client.setOptions(opt);

    QSignalSpy spy(&client, &EngineClient::moveReady);
    QVERIFY(client.startNewGame());
    QVERIFY2(spy.wait(15000), "引擎没有返回先手落子");
    const QList<QVariant> args = spy.takeFirst();
    const int x = args.at(0).toInt();
    const int y = args.at(1).toInt();
    qInfo() << "Tito first move:" << x << y;
    QVERIFY(x >= 0 && x < 15 && y >= 0 && y < 15);
}

void EngineTest::engineRepliesToTurn()
{
    const QString exe = pickEngine(QStringLiteral("Tito"));
    QVERIFY(!exe.isEmpty());

    EngineClient client;
    EngineOptions opt;
    opt.exePath = exe;
    opt.rule = RuleSet::FreeStyle;
    opt.engineIsBlack = false;
    opt.timeoutTurnMs = 1000;
    client.setOptions(opt);

    QSignalSpy spy(&client, &EngineClient::moveReady);
    QVERIFY(client.startNewGame());
    client.playOpponentMove(7, 7);
    QVERIFY2(spy.wait(15000), "引擎没有回应 TURN");
    const QList<QVariant> args = spy.takeFirst();
    qInfo() << "reply:" << args.at(0).toInt() << args.at(1).toInt();
}

void EngineTest::engineBoardSync()
{
    const QString exe = pickEngine(QStringLiteral("Tito"));
    QVERIFY(!exe.isEmpty());

    Board board;
    board.place(7, 7, Stone::Black);
    board.place(8, 8, Stone::White);
    board.place(6, 8, Stone::Black);

    EngineClient client;
    EngineOptions opt;
    opt.exePath = exe;
    opt.rule = RuleSet::FreeStyle;
    opt.engineIsBlack = false;
    opt.timeoutTurnMs = 1000;
    client.setOptions(opt);

    QSignalSpy spy(&client, &EngineClient::moveReady);
    QVERIFY(client.syncPosition(board));
    QVERIFY2(spy.wait(15000), "BOARD 同步后引擎没有落子");
    const QList<QVariant> args = spy.takeFirst();
    const int x = args.at(0).toInt();
    const int y = args.at(1).toInt();
    qInfo() << "sync reply:" << x << y;
    QVERIFY(board.isEmpty(x, y));
}

void EngineTest::allEnginesReply_data()
{
    QTest::addColumn<QString>("engine");
    const char *names[] = {"Rapfi", "Yixin2018", "Tito2014", "HForbid", "PentaZen2021",
                           "Pela2023", "Hewer12", "HGarden", "RenjuSolver"};
    for (const char *n : names)
        QTest::newRow(n) << QString::fromLatin1(n);
}

void EngineTest::allEnginesReply()
{
    QFETCH(QString, engine);
    const QString exe = pickEngine(engine);
    QVERIFY2(!exe.isEmpty(), qPrintable(engine + QStringLiteral(" not found")));

    EngineClient client;
    EngineOptions opt;
    opt.exePath = exe;
    opt.rule = RuleSet::Renju;
    opt.engineIsBlack = false;
    opt.timeoutTurnMs = 500;
    client.setOptions(opt);

    QSignalSpy spy(&client, &EngineClient::moveReady);
    QVERIFY(client.startNewGame());
    client.playOpponentMove(7, 7);
    QVERIFY2(spy.wait(25000), qPrintable(engine + QStringLiteral(" no reply in 25s")));
    const QList<QVariant> args = spy.takeFirst();
    const int x = args.at(0).toInt();
    const int y = args.at(1).toInt();
    qInfo().noquote() << engine << "replied" << x << y;
    QVERIFY(x >= 0 && x < 15 && y >= 0 && y < 15);
    QVERIFY(!(x == 7 && y == 7));
}

QTEST_MAIN(EngineTest)
#include "test_engine.moc"
