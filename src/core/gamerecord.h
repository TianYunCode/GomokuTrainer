#pragma once

#include <QString>
#include <vector>

#include "core/board.h"

namespace gomoku {

struct GameRecord {
    std::vector<Move> moves;
    RuleSet rule = RuleSet::Renju;
    Stone humanStone = Stone::Black;
    QString engineName;
    QString result;
    QString date;
    QString opening;
    QString playerBlack;
    QString playerWhite;
};

QString toSgf(const GameRecord &rec);
bool fromSgf(const QString &text, GameRecord *rec);
QString toJson(const GameRecord &rec);
bool fromJson(const QString &text, GameRecord *rec);

} // namespace gomoku

