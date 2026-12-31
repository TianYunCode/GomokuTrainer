#include "core/gamerecord.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace gomoku {

static QString sgfCoord(int x, int y)
{
    return QString(QChar('a' + x)) + QChar('a' + y);
}

static QString escapeSgf(const QString &s)
{
    QString out = s;
    out.replace('\\', QStringLiteral("\\\\"));
    out.replace(']', QStringLiteral("\\]"));
    return out;
}

QString toSgf(const GameRecord &rec)
{
    QString out = QStringLiteral("(;GM[4]FF[4]CA[UTF-8]AP[GomokuTrainer:1.3.0]SZ[15]");
    out += QStringLiteral("RU[") + (rec.rule == RuleSet::Renju ? QStringLiteral("Renju")
                                                               : QStringLiteral("Freestyle")) + QLatin1Char(']');
    out += QStringLiteral("PB[") + escapeSgf(rec.playerBlack.isEmpty() ? QStringLiteral("Black") : rec.playerBlack) + QLatin1Char(']');
    out += QStringLiteral("PW[") + escapeSgf(rec.playerWhite.isEmpty() ? QStringLiteral("White") : rec.playerWhite) + QLatin1Char(']');
    if (!rec.result.isEmpty())
        out += QStringLiteral("RE[") + escapeSgf(rec.result) + QLatin1Char(']');
    if (!rec.date.isEmpty())
        out += QStringLiteral("DT[") + escapeSgf(rec.date) + QLatin1Char(']');
    if (!rec.opening.isEmpty())
        out += QStringLiteral("GN[") + escapeSgf(rec.opening) + QLatin1Char(']');
    for (const Move &m : rec.moves) {
        out += QLatin1Char(';');
        out += (m.stone == Stone::Black ? QLatin1Char('B') : QLatin1Char('W'));
        out += QLatin1Char('[') + sgfCoord(m.x, m.y) + QLatin1Char(']');
    }
    out += QLatin1Char(')');
    return out;
}

static QString sgfProp(const QString &text, const QString &key)
{
    const QRegularExpression re(QStringLiteral("\\b") + key + QStringLiteral("\\[((?:\\\\.|[^\\]\\\\])*)\\]"));
    const QRegularExpressionMatch m = re.match(text);
    if (!m.hasMatch())
        return QString();
    QString v = m.captured(1);
    v.replace(QStringLiteral("\\]"), QStringLiteral("]"));
    v.replace(QStringLiteral("\\\\"), QStringLiteral("\\"));
    return v;
}

bool fromSgf(const QString &text, GameRecord *rec)
{
    if (!rec || text.trimmed().isEmpty())
        return false;
    GameRecord r;
    const QString ru = sgfProp(text, QStringLiteral("RU"));
    r.rule = ru.contains(QStringLiteral("Renju"), Qt::CaseInsensitive) ? RuleSet::Renju : RuleSet::FreeStyle;
    r.playerBlack = sgfProp(text, QStringLiteral("PB"));
    r.playerWhite = sgfProp(text, QStringLiteral("PW"));
    r.result = sgfProp(text, QStringLiteral("RE"));
    r.date = sgfProp(text, QStringLiteral("DT"));
    r.opening = sgfProp(text, QStringLiteral("GN"));

    const QRegularExpression moveRe(QStringLiteral(";\\s*([BW])\\s*\\[([a-o])([a-o])\\]"));
    QRegularExpressionMatchIterator it = moveRe.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        Move mv;
        mv.stone = m.captured(1) == QLatin1String("B") ? Stone::Black : Stone::White;
        mv.x = m.captured(2).at(0).unicode() - 'a';
        mv.y = m.captured(3).at(0).unicode() - 'a';
        if (mv.x < 0 || mv.x >= 15 || mv.y < 0 || mv.y >= 15)
            return false;
        r.moves.push_back(mv);
    }
    if (r.moves.empty())
        return false;
    *rec = r;
    return true;
}

QString toJson(const GameRecord &rec)
{
    QJsonObject o;
    o.insert(QStringLiteral("rule"), rec.rule == RuleSet::Renju ? QStringLiteral("renju") : QStringLiteral("freestyle"));
    o.insert(QStringLiteral("humanStone"), rec.humanStone == Stone::Black ? QStringLiteral("black") : QStringLiteral("white"));
    o.insert(QStringLiteral("engine"), rec.engineName);
    o.insert(QStringLiteral("result"), rec.result);
    o.insert(QStringLiteral("date"), rec.date);
    o.insert(QStringLiteral("opening"), rec.opening);
    o.insert(QStringLiteral("playerBlack"), rec.playerBlack);
    o.insert(QStringLiteral("playerWhite"), rec.playerWhite);
    QJsonArray arr;
    for (const Move &m : rec.moves) {
        QJsonObject mo;
        mo.insert(QStringLiteral("x"), m.x);
        mo.insert(QStringLiteral("y"), m.y);
        mo.insert(QStringLiteral("stone"), m.stone == Stone::Black ? 1 : 2);
        arr.append(mo);
    }
    o.insert(QStringLiteral("moves"), arr);
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Indented));
}

bool fromJson(const QString &text, GameRecord *rec)
{
    if (!rec)
        return false;
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return false;
    const QJsonObject o = doc.object();
    GameRecord r;
    r.rule = o.value(QStringLiteral("rule")).toString() == QLatin1String("freestyle") ? RuleSet::FreeStyle
                                                                                    : RuleSet::Renju;
    r.humanStone = o.value(QStringLiteral("humanStone")).toString() == QLatin1String("white") ? Stone::White
                                                                                              : Stone::Black;
    r.engineName = o.value(QStringLiteral("engine")).toString();
    r.result = o.value(QStringLiteral("result")).toString();
    r.date = o.value(QStringLiteral("date")).toString();
    r.opening = o.value(QStringLiteral("opening")).toString();
    r.playerBlack = o.value(QStringLiteral("playerBlack")).toString();
    r.playerWhite = o.value(QStringLiteral("playerWhite")).toString();
    for (const QJsonValue &v : o.value(QStringLiteral("moves")).toArray()) {
        const QJsonObject mo = v.toObject();
        Move m;
        m.x = mo.value(QStringLiteral("x")).toInt(-1);
        m.y = mo.value(QStringLiteral("y")).toInt(-1);
        m.stone = mo.value(QStringLiteral("stone")).toInt(0) == 1 ? Stone::Black : Stone::White;
        if (m.x < 0 || m.x >= 15 || m.y < 0 || m.y >= 15)
            return false;
        r.moves.push_back(m);
    }
    if (r.moves.empty())
        return false;
    *rec = r;
    return true;
}

} // namespace gomoku

