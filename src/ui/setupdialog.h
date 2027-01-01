#pragma once

#include <QDialog>

#include "core/board.h"
#include "core/engineregistry.h"

class QComboBox;
class QCheckBox;
class QLabel;
class QRadioButton;
class QSpinBox;

namespace gomoku {

struct GameSetup {
    RuleSet rule = RuleSet::Renju;
    Stone humanStone = Stone::Black;
    QString engineExe;
    int timeoutMs = 15000;
    bool showCoordinates = true;
    bool forbiddenLoses = false;
    int openingIndex = -1;        // -1 = 自由开局；否则为 allOpenings() 下标（连珠指定开局）
    int humanMoveLimitMs = 0;     // 0 = 不限时
    bool analysisEnabled = false;
    bool swapRule = false;        // 三手交换（连珠，人类执白时生效）
    bool hintCheck = true;        // 落子后提示引擎更推荐的着法
    int engineThreads = 1;        // Rapfi 线程数
    int engineHashMb = 256;       // 哈希内存（MB，Rapfi/INFO max_memory）
    bool ponder = false;          // 后台思考（Rapfi）
    bool swap2 = false;           // Swap2 开局（自由规则）
    bool rifOpening = false;      // RIF 开局 / 五手两打（连珠）
    bool soosorv8 = false;        // Soosorv-8 开局（连珠）
};

class SetupDialog : public QDialog {
    Q_OBJECT

public:
    explicit SetupDialog(QWidget *parent = nullptr);

    void setSetup(const GameSetup &setup);
    GameSetup setup() const;

private slots:
    void reloadEngines();
    void updateRuleHint();

private:
    void persist();

    QRadioButton *freeRule_ = nullptr;
    QRadioButton *renjuRule_ = nullptr;
    QRadioButton *playBlack_ = nullptr;
    QRadioButton *playWhite_ = nullptr;
    QComboBox *engineBox_ = nullptr;
    QComboBox *openingBox_ = nullptr;
    QLabel *engineHint_ = nullptr;
    QSpinBox *timeoutBox_ = nullptr;
    QSpinBox *humanLimitBox_ = nullptr;
    QCheckBox *coordsBox_ = nullptr;
    QCheckBox *forbiddenLosesBox_ = nullptr;
    QCheckBox *analysisBox_ = nullptr;
    QCheckBox *swapBox_ = nullptr;
    QCheckBox *hintCheckBox_ = nullptr;
    QSpinBox *threadBox_ = nullptr;
    QSpinBox *hashBox_ = nullptr;
    QCheckBox *ponderBox_ = nullptr;
    QCheckBox *swap2Box_ = nullptr;
    QCheckBox *rifOpeningBox_ = nullptr;
    QCheckBox *soosorv8Box_ = nullptr;

    QVector<EngineEntry> engines_;
};

} // namespace gomoku
