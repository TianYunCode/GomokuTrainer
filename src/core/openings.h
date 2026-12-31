#pragma once

#include <QString>
#include <vector>

#include "core/board.h"

namespace gomoku {

struct OpeningInfo {
    bool valid = false;
    bool direct = false;   // true = 直止, false = 斜止
    QString nameCn;        // 花月
    QString nameEn;        // Kagetsu
    QString label() const { return valid ? nameCn + QStringLiteral("（") + nameEn + QStringLiteral("）") : QString(); }
};

// 根据前三手（黑、白、黑）识别 26 种连珠开局；不匹配返回 valid=false。
OpeningInfo recognizeOpening(const std::vector<Move> &history);

// 所有 26 种开局（用于开局列表/选择）
struct OpeningDef {
    bool direct;
    int dx;   // 黑3 相对黑1 的 x 偏移（棋盘坐标，y 向下为正）
    int dy;
    const char *cn;
    const char *en;
};
const std::vector<OpeningDef> &allOpenings();

} // namespace gomoku

