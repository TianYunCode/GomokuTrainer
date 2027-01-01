#include <QtTest>

#include "core/gamerecord.h"
#include "core/openings.h"

using namespace gomoku;

class CoreExtraTest : public QObject {
    Q_OBJECT
private slots:
    void openingDirect_data();
    void openingDirect();
    void openingIndirect_data();
    void openingIndirect();
    void openingSymmetry();
    void sgfRoundTrip();
    void sgfRejectInvalid();
    void jsonRoundTrip();
    void sgfVariationsRoundTrip();
    void jsonVariationsRoundTrip();
};

void CoreExtraTest::openingDirect_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<int>("bx");
    QTest::addColumn<int>("by");
    QTest::newRow("寒星") << QStringLiteral("寒星") << 0 << -2;
    QTest::newRow("花月") << QStringLiteral("花月") << 1 << -1;
    QTest::newRow("浦月-direct? no") << QStringLiteral("游星") << 2 << 2;
    QTest::newRow("丘月") << QStringLiteral("丘月") << 1 << 1;
}

void CoreExtraTest::openingDirect()
{
    QFETCH(QString, name);
    QFETCH(int, bx);
    QFETCH(int, by);
    std::vector<Move> h;
    h.push_back(Move{7, 7, Stone::Black});
    h.push_back(Move{8, 7, Stone::White});
    h.push_back(Move{7 + bx, 7 + by, Stone::Black});
    const OpeningInfo info = recognizeOpening(h);
    QVERIFY(info.valid);
    QVERIFY(info.direct);
    QCOMPARE(info.nameCn, name);
}

void CoreExtraTest::openingIndirect_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<int>("bx");
    QTest::addColumn<int>("by");
    QTest::newRow("长星") << QStringLiteral("长星") << 2 << -2;
    QTest::newRow("浦月") << QStringLiteral("浦月") << 1 << 1;
    QTest::newRow("彗星") << QStringLiteral("彗星") << -2 << 2;
    QTest::newRow("明星") << QStringLiteral("明星") << 0 << 2;
}

void CoreExtraTest::openingIndirect()
{
    QFETCH(QString, name);
    QFETCH(int, bx);
    QFETCH(int, by);
    std::vector<Move> h;
    h.push_back(Move{7, 7, Stone::Black});
    h.push_back(Move{8, 6, Stone::White});
    h.push_back(Move{7 + bx, 7 + by, Stone::Black});
    const OpeningInfo info = recognizeOpening(h);
    QVERIFY(info.valid);
    QVERIFY(!info.direct);
    QCOMPARE(info.nameCn, name);
}

void CoreExtraTest::openingSymmetry()
{
    // 旋转 180° 后的花月（黑1、白2、黑3 关于中心对称）
    std::vector<Move> h;
    h.push_back(Move{7, 7, Stone::Black});
    h.push_back(Move{6, 7, Stone::White});
    h.push_back(Move{6, 8, Stone::Black});
    const OpeningInfo info = recognizeOpening(h);
    QVERIFY(info.valid);
    QCOMPARE(info.nameCn, QStringLiteral("花月"));
}

void CoreExtraTest::sgfRoundTrip()
{
    GameRecord rec;
    rec.rule = RuleSet::Renju;
    rec.playerBlack = QStringLiteral("Me");
    rec.playerWhite = QStringLiteral("Rapfi");
    rec.result = QStringLiteral("B+");
    rec.date = QStringLiteral("2026-12-31");
    rec.opening = QStringLiteral("花月");
    rec.moves = {{7, 7, Stone::Black}, {8, 7, Stone::White}, {7, 6, Stone::Black}, {9, 9, Stone::White}};
    const QString sgf = toSgf(rec);
    QVERIFY(sgf.startsWith(QStringLiteral("(;GM[4]")));
    GameRecord out;
    QVERIFY(fromSgf(sgf, &out));
    QCOMPARE(out.moves.size(), rec.moves.size());
    for (size_t i = 0; i < rec.moves.size(); ++i) {
        QCOMPARE(out.moves[i].x, rec.moves[i].x);
        QCOMPARE(out.moves[i].y, rec.moves[i].y);
        QCOMPARE(out.moves[i].stone, rec.moves[i].stone);
    }
    QCOMPARE(out.rule, RuleSet::Renju);
    QCOMPARE(out.opening, QStringLiteral("花月"));
    QCOMPARE(out.playerWhite, QStringLiteral("Rapfi"));
}

void CoreExtraTest::sgfRejectInvalid()
{
    GameRecord out;
    QVERIFY(!fromSgf(QStringLiteral("garbage"), &out));
    QVERIFY(!fromSgf(QStringLiteral("(;GM[4]SZ[15];B[zz])"), &out));
}

void CoreExtraTest::jsonRoundTrip()
{
    GameRecord rec;
    rec.rule = RuleSet::FreeStyle;
    rec.humanStone = Stone::White;
    rec.engineName = QStringLiteral("Rapfi");
    rec.result = QStringLiteral("你赢了");
    rec.moves = {{7, 7, Stone::Black}, {8, 8, Stone::White}};
    GameRecord out;
    QVERIFY(fromJson(toJson(rec), &out));
    QCOMPARE(out.rule, RuleSet::FreeStyle);
    QCOMPARE(out.humanStone, Stone::White);
    QCOMPARE(out.engineName, QStringLiteral("Rapfi"));
    QCOMPARE(out.moves.size(), size_t(2));
}


void CoreExtraTest::sgfVariationsRoundTrip()
{
    GameRecord rec;
    rec.rule = RuleSet::Renju;
    rec.moves = {{7, 7, Stone::Black}, {8, 7, Stone::White}, {7, 8, Stone::Black}};
    rec.variations = {
        {{7, 7, Stone::Black}, {8, 7, Stone::White}, {7, 8, Stone::Black}, {8, 8, Stone::White}, {6, 6, Stone::Black}},
        {{7, 7, Stone::Black}, {8, 7, Stone::White}, {7, 8, Stone::Black}, {6, 8, Stone::White}, {9, 9, Stone::Black}},
    };
    const QString sgf = toSgfWithVariations(rec);
    GameRecord out;
    QVERIFY(fromSgfWithVariations(sgf, &out));
    QCOMPARE(out.moves.size(), rec.moves.size());
    QCOMPARE(out.variations.size(), size_t(2));
    QCOMPARE(out.variations[0].back().x, 6);
    QCOMPARE(out.variations[0].back().y, 6);
    QCOMPARE(out.variations[1].back().x, 9);
    QCOMPARE(out.variations[1].back().y, 9);
}

void CoreExtraTest::jsonVariationsRoundTrip()
{
    GameRecord rec;
    rec.rule = RuleSet::Renju;
    rec.moves = {{7, 7, Stone::Black}, {8, 7, Stone::White}};
    rec.variations = {{{7, 7, Stone::Black}, {8, 7, Stone::White}, {9, 9, Stone::Black}}};
    GameRecord out;
    QVERIFY(fromJson(toJson(rec), &out));
    QCOMPARE(out.variations.size(), size_t(1));
    QCOMPARE(out.variations[0].size(), size_t(3));
    QCOMPARE(out.variations[0].back().x, 9);
    QCOMPARE(out.variations[0].back().y, 9);
}

QTEST_MAIN(CoreExtraTest)
#include "test_core_extra.moc"

