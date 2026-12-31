#pragma once

#include <QPoint>
#include <QString>

#include <vector>

namespace gomoku {

enum class Stone : unsigned char {
    Empty = 0,
    Black = 1,
    White = 2,
};

inline Stone opponentOf(Stone s)
{
    return s == Stone::Black ? Stone::White : Stone::Black;
}

QString stoneName(Stone s);

struct Move {
    int x = 0;
    int y = 0;
    Stone stone = Stone::Empty;
};

enum class RuleSet {
    FreeStyle, // 无禁手
    Renju,     // 有禁手（连珠）
};

struct MoveResult {
    bool forbidden = false;  // 黑方禁手
    QString reason;          // 禁手/胜利原因
    bool gameOver = false;
    Stone winner = Stone::Empty;
    std::vector<QPoint> line; // 成五的连珠
};

class Board {
public:
    explicit Board(int size = 15);

    int size() const { return n_; }
    void reset();

    bool inBounds(int x, int y) const { return x >= 0 && y >= 0 && x < n_ && y < n_; }
    Stone at(int x, int y) const;
    bool isEmpty(int x, int y) const { return inBounds(x, y) && at(x, y) == Stone::Empty; }

    bool place(int x, int y, Stone s);
    void pop();

    const std::vector<Move> &history() const { return history_; }
    const std::vector<Stone> &cells() const { return cells_; }
    int moveCount() const { return static_cast<int>(history_.size()); }
    Stone lastStone() const { return history_.empty() ? Stone::Empty : history_.back().stone; }
    QPoint lastPoint() const;

private:
    int n_ = 15;
    std::vector<Stone> cells_;
    std::vector<Move> history_;
};

// 判断刚刚落在 (x,y) 的子在同一直线上是否构成 >= minLength 连（返回该连的所有点）。
bool findLine(const Board &b, int x, int y, int minLength, std::vector<QPoint> *line);

// 黑方是否禁手（调用前该点必须是黑子）。reason 返回 长连 / 四四 / 三三。
bool isForbiddenBlackMove(const Board &b, int x, int y, QString *reason = nullptr);

// 判定刚落下的这一手（子已在棋盘上）的结果。
MoveResult judgeMove(const Board &b, int x, int y, RuleSet rule);

} // namespace gomoku
