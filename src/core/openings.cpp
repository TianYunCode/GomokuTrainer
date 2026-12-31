#include "core/openings.h"

#include <QPoint>

namespace gomoku {

const std::vector<OpeningDef> &allOpenings()
{
    static const std::vector<OpeningDef> table = {
        // 直止：白2 在 (1,0)
        {true, 0, -2, "寒星", "Kansei"},
        {true, 1, -2, "溪月", "Keigetsu"},
        {true, 2, -2, "疏星", "Sosei"},
        {true, 1, -1, "花月", "Kagetsu"},
        {true, 2, -1, "残月", "Zangetsu"},
        {true, 1, 0, "雨月", "Ugetsu"},
        {true, 2, 0, "金星", "Kinsei"},
        {true, 0, 1, "松月", "Shogetsu"},
        {true, 1, 1, "丘月", "Kyugetsu"},
        {true, 2, 1, "新月", "Shingetsu"},
        {true, 0, 2, "瑞星", "Zuigetsu"},
        {true, 1, 2, "山月", "Sangetsu"},
        {true, 2, 2, "游星", "Yusei"},
        // 斜止：白2 在 (1,-1)
        {false, 2, -2, "长星", "Chosei"},
        {false, 2, -1, "峡月", "Kyogetsu"},
        {false, 2, 0, "恒星", "Kosei"},
        {false, 2, 1, "水月", "Suigetsu"},
        {false, 2, 2, "流星", "Ryusei"},
        {false, 1, 0, "云月", "Ungetsu"},
        {false, 1, 1, "浦月", "Hogetsu"},
        {false, 1, 2, "岚月", "Rangetsu"},
        {false, 0, 1, "银月", "Gingetsu"},
        {false, 0, 2, "明星", "Myojo"},
        {false, -1, 1, "斜月", "Shagetsu"},
        {false, -1, 2, "名月", "Meigetsu"},
        {false, -2, 2, "彗星", "Suisei"},
    };
    return table;
}

static QPoint transform(int mode, QPoint p)
{
    switch (mode) {
    case 0: return p;
    case 1: return QPoint(-p.y(), p.x());
    case 2: return QPoint(-p.x(), -p.y());
    case 3: return QPoint(p.y(), -p.x());
    case 4: return QPoint(-p.x(), p.y());
    case 5: return QPoint(p.x(), -p.y());
    case 6: return QPoint(p.y(), p.x());
    default: return QPoint(-p.y(), -p.x());
    }
}

OpeningInfo recognizeOpening(const std::vector<Move> &history)
{
    OpeningInfo info;
    if (history.size() < 3)
        return info;
    if (history[0].stone != Stone::Black || history[1].stone != Stone::White
        || history[2].stone != Stone::Black)
        return info;

    const QPoint w2(history[1].x - history[0].x, history[1].y - history[0].y);
    const QPoint b3(history[2].x - history[0].x, history[2].y - history[0].y);

    for (int mode = 0; mode < 8; ++mode) {
        const QPoint tw = transform(mode, w2);
        const QPoint tb = transform(mode, b3);
        bool direct = false;
        bool matched = false;
        if (tw == QPoint(1, 0)) {
            direct = true;
            matched = true;
        } else if (tw == QPoint(1, -1)) {
            direct = false;
            matched = true;
        }
        if (!matched)
            continue;
        for (const OpeningDef &d : allOpenings()) {
            if (d.direct == direct && d.dx == tb.x() && d.dy == tb.y()) {
                info.valid = true;
                info.direct = direct;
                info.nameCn = QString::fromUtf8(d.cn);
                info.nameEn = QString::fromLatin1(d.en);
                return info;
            }
        }
    }
    return info;
}

} // namespace gomoku

