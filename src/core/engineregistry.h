#pragma once

#include <QString>
#include <QVector>

namespace gomoku {

struct EngineEntry {
    QString name;     // 展示名，例如 HForbid（支持禁手）
    QString exePath;  // 完整路径
    QString folder;   // 所在目录
};

class EngineRegistry {
public:
    // 内置引擎目录：优先环境变量 GOMOKU_ENGINE_DIR（测试用），
    // 其次 exe 同目录的 AIEngine，再次 exe 上一级的 AIEngine（构建目录）。
    static QString defaultEngineDir();

    // 递归扫描目录下 pbrain-*.exe（最多 2 层）
    static QVector<EngineEntry> scan(const QString &dir);

    // 由 exe 路径得到展示名（如 HForbid（支持禁手））
    static QString displayNameFor(const QString &exePath);
};

} // namespace gomoku
