#include "core/board.h"

#include <QObject>

#include <unordered_map>

namespace gomoku {

QString stoneName(Stone s)
{
    switch (s) {
    case Stone::Black:
        return QObject::tr("黑");
    case Stone::White:
        return QObject::tr("白");
    default:
        return QObject::tr("空");
    }
}

Board::Board(int size)
    : n_(size)
{
    reset();
}

void Board::reset()
{
    cells_.assign(static_cast<size_t>(n_ * n_), Stone::Empty);
    history_.clear();
}

Stone Board::at(int x, int y) const
{
    if (!inBounds(x, y))
        return Stone::Empty;
    return cells_[static_cast<size_t>(y * n_ + x)];
}

bool Board::place(int x, int y, Stone s)
{
    if (!isEmpty(x, y) || s == Stone::Empty)
        return false;
    cells_[static_cast<size_t>(y * n_ + x)] = s;
    history_.push_back(Move{x, y, s});
    return true;
}

void Board::pop()
{
    if (history_.empty())
        return;
    const Move m = history_.back();
    history_.pop_back();
    cells_[static_cast<size_t>(m.y * n_ + m.x)] = Stone::Empty;
}

QPoint Board::lastPoint() const
{
    if (history_.empty())
        return QPoint(-1, -1);
    return QPoint(history_.back().x, history_.back().y);
}

namespace {

const int kDx[4] = {1, 0, 1, 1};
const int kDy[4] = {0, 1, 1, -1};

struct Grid {
    int n;
    std::vector<Stone> &cells;

    Stone at(int x, int y) const { return cells[static_cast<size_t>(y * n + x)]; }
    void set(int x, int y, Stone s) const { cells[static_cast<size_t>(y * n + x)] = s; }
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < n && y < n; }
};

Grid makeGrid(const Board &b, std::vector<Stone> &scratch)
{
    scratch = b.cells();
    return Grid{b.size(), scratch};
}

// 以 (x,y) 为起点，沿 (dx,dy) 方向连续同色子的个数（包含自身）。
int runLength(const Grid &g, int x, int y, int dx, int dy, Stone s)
{
    int n = 1;
    for (int k = 1;; ++k) {
        const int nx = x + dx * k;
        const int ny = y + dy * k;
        if (!g.inside(nx, ny) || g.at(nx, ny) != s)
            break;
        ++n;
    }
    for (int k = 1;; ++k) {
        const int nx = x - dx * k;
        const int ny = y - dy * k;
        if (!g.inside(nx, ny) || g.at(nx, ny) != s)
            break;
        ++n;
    }
    return n;
}

// 连续段的偏移范围（相对 (x,y)），用于判断某点是否落在这条连里。
void runRange(const Grid &g, int x, int y, int dx, int dy, Stone s, int *lo, int *hi)
{
    int a = 0;
    int b = 0;
    for (int k = 1;; ++k) {
        if (!g.inside(x + dx * k, y + dy * k) || g.at(x + dx * k, y + dy * k) != s)
            break;
        ++b;
    }
    for (int k = 1;; ++k) {
        if (!g.inside(x - dx * k, y - dy * k) || g.at(x - dx * k, y - dy * k) != s)
            break;
        --a;
    }
    *lo = a;
    *hi = b;
}

int offsetOf(int px, int py, int x, int y, int dx, int dy)
{
    if (dx != 0)
        return (px - x) / dx;
    return (py - y) / dy;
}

bool hasOverlineAt(const Grid &g, int x, int y)
{
    for (int d = 0; d < 4; ++d) {
        if (runLength(g, x, y, kDx[d], kDy[d], Stone::Black) >= 6)
            return true;
    }
    return false;
}

// 在 (x,y) 处补一子后，该方向上能成五的点的个数；
// 只有这条五分连同时包含 pivot(x,y) 与该落点时才计入。
int winningPointsInDir(const Grid &g, int x, int y, int dx, int dy, int px, int py)
{
    int count = 0;
    for (int k = -4; k <= 4; ++k) {
        if (k == 0)
            continue;
        const int ex = x + dx * k;
        const int ey = y + dy * k;
        if (!g.inside(ex, ey) || g.at(ex, ey) != Stone::Empty)
            continue;

        g.set(ex, ey, Stone::Black);
        if (runLength(g, ex, ey, dx, dy, Stone::Black) == 5) {
            int lo = 0;
            int hi = 0;
            runRange(g, ex, ey, dx, dy, Stone::Black, &lo, &hi);
            const int offP = offsetOf(px, py, ex, ey, dx, dy);
            const int offSelf = 0;
            if (offP >= lo && offP <= hi && offSelf >= lo && offSelf <= hi)
                ++count;
        }
        g.set(ex, ey, Stone::Empty);
    }
    return count;
}

int countFours(const Grid &g, int x, int y)
{
    int fours = 0;
    for (int d = 0; d < 4; ++d) {
        if (winningPointsInDir(g, x, y, kDx[d], kDy[d], x, y) >= 1)
            ++fours;
    }
    return fours;
}

struct FoulMemo {
    std::unordered_map<unsigned long long, bool> values;
};

unsigned long long gridKey(const Grid &g, int x, int y)
{
    unsigned long long h = 1469598103934665603ULL;
    for (Stone s : g.cells) {
        h ^= static_cast<unsigned char>(s);
        h *= 1099511628211ULL;
    }
    h ^= static_cast<unsigned long long>(x + 1);
    h *= 1099511628211ULL;
    h ^= static_cast<unsigned long long>(y + 1);
    h *= 1099511628211ULL;
    return h;
}

int countThrees(const Grid &g, int x, int y, FoulMemo &memo, int depth);

bool isFoulAt(const Grid &g, int x, int y, FoulMemo &memo, int depth)
{
    const unsigned long long key = gridKey(g, x, y);
    const auto found = memo.values.find(key);
    if (found != memo.values.end())
        return found->second;

    bool result = false;
    if (hasOverlineAt(g, x, y))
        result = true;
    else if (countFours(g, x, y) >= 2)
        result = true;
    else if (depth < g.n * g.n && countThrees(g, x, y, memo, depth + 1) >= 2)
        result = true;
    memo.values[key] = result;
    return result;
}

bool isStraightFourInDir(const Grid &g, int x, int y, int dx, int dy, int px, int py)
{
    return winningPointsInDir(g, x, y, dx, dy, px, py) >= 2;
}

// x,y 为已落下的黑子；数出各方向上「活三」的数量。
int countThrees(const Grid &g, int x, int y, FoulMemo &memo, int depth)
{
    int threes = 0;
    for (int d = 0; d < 4; ++d) {
        const int dx = kDx[d];
        const int dy = kDy[d];
        bool found = false;
        for (int k = -4; k <= 4 && !found; ++k) {
            if (k == 0)
                continue;
            const int ex = x + dx * k;
            const int ey = y + dy * k;
            if (!g.inside(ex, ey) || g.at(ex, ey) != Stone::Empty)
                continue;

            g.set(ex, ey, Stone::Black);
            if (!hasOverlineAt(g, ex, ey)
                && isStraightFourInDir(g, ex, ey, dx, dy, x, y)
                && !isFoulAt(g, ex, ey, memo, depth)) {
                found = true;
            }
            g.set(ex, ey, Stone::Empty);
        }
        if (found)
            ++threes;
    }
    return threes;
}

} // namespace

bool findLine(const Board &b, int x, int y, int minLength, std::vector<QPoint> *line)
{
    const Stone s = b.at(x, y);
    if (s == Stone::Empty)
        return false;

    std::vector<Stone> scratch;
    const Grid g = makeGrid(b, scratch);

    for (int d = 0; d < 4; ++d) {
        const int dx = kDx[d];
        const int dy = kDy[d];
        if (runLength(g, x, y, dx, dy, s) < minLength)
            continue;
        if (!line)
            return true;

        int lo = 0;
        int hi = 0;
        runRange(g, x, y, dx, dy, s, &lo, &hi);
        line->clear();
        for (int k = lo; k <= hi; ++k)
            line->push_back(QPoint(x + dx * k, y + dy * k));
        return true;
    }
    return false;
}

bool isForbiddenBlackMove(const Board &b, int x, int y, QString *reason)
{
    if (b.at(x, y) != Stone::Black)
        return false;

    std::vector<Stone> scratch;
    const Grid g = makeGrid(b, scratch);

    if (hasOverlineAt(g, x, y)) {
        if (reason)
            *reason = QObject::tr("长连禁手（黑方连成六子以上）");
        return true;
    }
    // 正好成五优先于四四/三三禁手
    for (int d = 0; d < 4; ++d) {
        if (runLength(g, x, y, kDx[d], kDy[d], Stone::Black) == 5)
            return false;
    }
    if (countFours(g, x, y) >= 2) {
        if (reason)
            *reason = QObject::tr("四四禁手（同时形成两个四）");
        return true;
    }
    FoulMemo memo;
    if (countThrees(g, x, y, memo, 0) >= 2) {
        if (reason)
            *reason = QObject::tr("三三禁手（同时形成两个活三）");
        return true;
    }
    return false;
}

MoveResult judgeMove(const Board &b, int x, int y, RuleSet rule)
{
    MoveResult r;
    const Stone s = b.at(x, y);
    if (s == Stone::Empty)
        return r;

    if (rule == RuleSet::FreeStyle) {
        std::vector<QPoint> line;
        if (findLine(b, x, y, 5, &line)) {
            r.gameOver = true;
            r.winner = s;
            r.line = line;
            r.reason = QObject::tr("%1方五连获胜").arg(stoneName(s));
        }
        return r;
    }

    // 连珠规则
    if (s == Stone::Black) {
        if (isForbiddenBlackMove(b, x, y, &r.reason)) {
            r.forbidden = true;
            r.gameOver = true;
            r.winner = Stone::White;
            return r;
        }
        std::vector<QPoint> line;
        if (findLine(b, x, y, 5, &line)) {
            r.gameOver = true;
            r.winner = Stone::Black;
            r.line = line;
            r.reason = QObject::tr("黑方成五获胜");
        }
        return r;
    }

    std::vector<QPoint> line;
    if (findLine(b, x, y, 5, &line)) {
        r.gameOver = true;
        r.winner = Stone::White;
        r.line = line;
        r.reason = QObject::tr("白方五连（含长连）获胜");
    }
    return r;
}

} // namespace gomoku
