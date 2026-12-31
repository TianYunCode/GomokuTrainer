#include <QtTest>

#include "core/board.h"

using namespace gomoku;

class RulesTest : public QObject {
    Q_OBJECT

private slots:
    void freeStyleFiveWins();
    void freeStyleOverlineWins();
    void renjuBlackExactFiveWins();
    void renjuBlackOverlineForbidden();
    void renjuWhiteOverlineWins();
    void renjuDoubleFourForbidden();
    void renjuDoubleThreeForbidden();
    void renjuOpenFourIsNotDoubleFour();
    void renjuSingleThreeIsLegal();
    void renjuBlockedThreeIsLegal();
    void renjuForbiddenHelperReason();
};

static void put(Board &b, std::initializer_list<QPoint> pts, Stone s)
{
    for (const QPoint &p : pts)
        b.place(p.x(), p.y(), s);
}

void RulesTest::freeStyleFiveWins()
{
    Board b;
    put(b, {QPoint(3, 7), QPoint(4, 7), QPoint(5, 7), QPoint(6, 7)}, Stone::Black);
    put(b, {QPoint(3, 9), QPoint(4, 9), QPoint(5, 9)}, Stone::White);
    QVERIFY(b.place(7, 7, Stone::Black));
    const MoveResult r = judgeMove(b, 7, 7, RuleSet::FreeStyle);
    QVERIFY(r.gameOver);
    QCOMPARE(r.winner, Stone::Black);
    QCOMPARE(static_cast<int>(r.line.size()), 5);
}

void RulesTest::freeStyleOverlineWins()
{
    Board b;
    put(b, {QPoint(3, 7), QPoint(4, 7), QPoint(5, 7), QPoint(6, 7), QPoint(7, 7)}, Stone::Black);
    QVERIFY(b.place(8, 7, Stone::Black));
    const MoveResult r = judgeMove(b, 8, 7, RuleSet::FreeStyle);
    QVERIFY(r.gameOver);
    QCOMPARE(r.winner, Stone::Black);
    QCOMPARE(static_cast<int>(r.line.size()), 6);
}

void RulesTest::renjuBlackExactFiveWins()
{
    Board b;
    put(b, {QPoint(4, 7), QPoint(5, 7), QPoint(6, 7), QPoint(7, 7)}, Stone::Black);
    QVERIFY(b.place(8, 7, Stone::Black));
    const MoveResult r = judgeMove(b, 8, 7, RuleSet::Renju);
    QVERIFY(!r.forbidden);
    QVERIFY(r.gameOver);
    QCOMPARE(r.winner, Stone::Black);
}

void RulesTest::renjuBlackOverlineForbidden()
{
    Board b;
    put(b, {QPoint(3, 7), QPoint(4, 7), QPoint(5, 7), QPoint(6, 7), QPoint(7, 7)}, Stone::Black);
    QVERIFY(b.place(8, 7, Stone::Black));
    QString reason;
    QVERIFY(isForbiddenBlackMove(b, 8, 7, &reason));
    QVERIFY(reason.contains(QStringLiteral("长连")));

    const MoveResult r = judgeMove(b, 8, 7, RuleSet::Renju);
    QVERIFY(r.forbidden);
    QCOMPARE(r.winner, Stone::White);
}

void RulesTest::renjuWhiteOverlineWins()
{
    Board b;
    put(b, {QPoint(3, 5), QPoint(4, 5), QPoint(5, 5), QPoint(6, 5), QPoint(7, 5)}, Stone::White);
    put(b, {QPoint(3, 9), QPoint(4, 9)}, Stone::Black);
    QVERIFY(b.place(8, 5, Stone::White));
    const MoveResult r = judgeMove(b, 8, 5, RuleSet::Renju);
    QVERIFY(r.gameOver);
    QCOMPARE(r.winner, Stone::White);
}

void RulesTest::renjuDoubleFourForbidden()
{
    Board b;
    // 横向 (4,7)(5,7)(6,7) + 纵向 (7,4)(7,5)(7,6)，落 (7,7) 同时形成两个四
    put(b, {QPoint(4, 7), QPoint(5, 7), QPoint(6, 7)}, Stone::Black);
    put(b, {QPoint(7, 4), QPoint(7, 5), QPoint(7, 6)}, Stone::Black);
    QVERIFY(b.place(7, 7, Stone::Black));
    QString reason;
    QVERIFY(isForbiddenBlackMove(b, 7, 7, &reason));
    QVERIFY(reason.contains(QStringLiteral("四四")));
}

void RulesTest::renjuDoubleThreeForbidden()
{
    Board b;
    // 横向 (5,7)(6,7) + 纵向 (7,5)(7,6)，落 (7,7) 同时形成两个活三
    put(b, {QPoint(5, 7), QPoint(6, 7)}, Stone::Black);
    put(b, {QPoint(7, 5), QPoint(7, 6)}, Stone::Black);
    QVERIFY(b.place(7, 7, Stone::Black));
    QString reason;
    QVERIFY(isForbiddenBlackMove(b, 7, 7, &reason));
    QVERIFY(reason.contains(QStringLiteral("三三")));
}

void RulesTest::renjuOpenFourIsNotDoubleFour()
{
    Board b;
    // . B B B + B = . B B B B .  只有两个成活点，算一个四，不是四四
    put(b, {QPoint(5, 7), QPoint(6, 7), QPoint(7, 7)}, Stone::Black);
    QVERIFY(b.place(8, 7, Stone::Black));
    QString reason;
    QVERIFY(!isForbiddenBlackMove(b, 8, 7, &reason));
}

void RulesTest::renjuSingleThreeIsLegal()
{
    Board b;
    put(b, {QPoint(5, 7), QPoint(6, 7)}, Stone::Black);
    QVERIFY(b.place(7, 7, Stone::Black));
    QString reason;
    QVERIFY(!isForbiddenBlackMove(b, 7, 7, &reason));
}

void RulesTest::renjuBlockedThreeIsLegal()
{
    Board b;
    // 横向活三，纵向白子堵住一端 —— 只有一个活三，不算三三
    put(b, {QPoint(5, 7), QPoint(6, 7)}, Stone::Black);
    put(b, {QPoint(7, 4), QPoint(7, 5)}, Stone::Black);
    put(b, {QPoint(7, 3)}, Stone::White);
    QVERIFY(b.place(7, 7, Stone::Black));
    QString reason;
    QVERIFY(!isForbiddenBlackMove(b, 7, 7, &reason));
}

void RulesTest::renjuForbiddenHelperReason()
{
    Board b;
    QVERIFY(!isForbiddenBlackMove(b, 7, 7));
}

QTEST_MAIN(RulesTest)
#include "test_rules.moc"
