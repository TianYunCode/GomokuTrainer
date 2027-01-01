#include "ui/setupdialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

#include "core/openings.h"

using namespace gomoku;

SetupDialog::SetupDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("开始新对局"));
    setModal(true);
    setMinimumWidth(460);

    auto *root = new QVBoxLayout(this);

    auto *ruleBox = new QGroupBox(tr("规则"), this);
    auto *ruleLayout = new QVBoxLayout(ruleBox);
    freeRule_ = new QRadioButton(tr("无禁手（自由规则）—— 五连及长连都算赢"), ruleBox);
    renjuRule_ = new QRadioButton(tr("有禁手（连珠规则）—— 黑方三三 / 四四 / 长连判负"), ruleBox);
    ruleLayout->addWidget(freeRule_);
    ruleLayout->addWidget(renjuRule_);
    root->addWidget(ruleBox);

    auto *sideBox = new QGroupBox(tr("执子"), this);
    auto *sideLayout = new QHBoxLayout(sideBox);
    playBlack_ = new QRadioButton(tr("我执黑（先手）"), sideBox);
    playWhite_ = new QRadioButton(tr("我执白（后手）"), sideBox);
    sideLayout->addWidget(playBlack_);
    sideLayout->addWidget(playWhite_);
    sideLayout->addStretch(1);
    root->addWidget(sideBox);

    auto *engineBox = new QGroupBox(tr("引擎"), this);
    auto *engineLayout = new QVBoxLayout(engineBox);

    auto *engineRow = new QHBoxLayout;
    engineRow->addWidget(new QLabel(tr("选择:"), engineBox));
    engineBox_ = new QComboBox(engineBox);
    engineBox_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    engineRow->addWidget(engineBox_, 1);
    engineLayout->addLayout(engineRow);

    engineHint_ = new QLabel(engineBox);
    engineHint_->setWordWrap(true);
    engineHint_->setStyleSheet(QStringLiteral("color:#8a6d3b;"));
    engineLayout->addWidget(engineHint_);

    root->addWidget(engineBox);

    auto *optionsBox = new QGroupBox(tr("对局选项"), this);
    auto *form = new QFormLayout(optionsBox);
    timeoutBox_ = new QSpinBox(optionsBox);
    timeoutBox_->setRange(200, 60000);
    timeoutBox_->setSingleStep(500);
    timeoutBox_->setSuffix(tr(" 毫秒"));
    form->addRow(tr("每手思考时限:"), timeoutBox_);
    openingBox_ = new QComboBox(optionsBox);
    openingBox_->addItem(tr("自由开局（不使用指定开局）"), -1);
    for (int i = 0; i < static_cast<int>(allOpenings().size()); ++i) {
        const OpeningDef &d = allOpenings()[static_cast<size_t>(i)];
        openingBox_->addItem(QStringLiteral("%1（%2）").arg(QString::fromUtf8(d.cn),
                                                          QString::fromLatin1(d.en)), i);
    }
    form->addRow(tr("开局（连珠指定开局）:"), openingBox_);
    humanLimitBox_ = new QSpinBox(optionsBox);
    humanLimitBox_->setRange(0, 600);
    humanLimitBox_->setSuffix(tr(" 秒（0=不限时）"));
    form->addRow(tr("我的每手时限:"), humanLimitBox_);
    coordsBox_ = new QCheckBox(tr("在棋盘上显示坐标"), optionsBox);
    form->addRow(QString(), coordsBox_);
    forbiddenLosesBox_ = new QCheckBox(tr("黑方走出禁手直接判负（否则不允许落子）"), optionsBox);
    form->addRow(QString(), forbiddenLosesBox_);
    analysisBox_ = new QCheckBox(tr("开局后自动分析（Rapfi/Yixin 支持多点分析）"), optionsBox);
    form->addRow(QString(), analysisBox_);
    swapBox_ = new QCheckBox(tr("三手交换（连珠，人类执白时前三手后可选择交换执子）"), optionsBox);
    form->addRow(QString(), swapBox_);
    hintCheckBox_ = new QCheckBox(tr("落子后提示引擎更推荐的着法"), optionsBox);
    form->addRow(QString(), hintCheckBox_);
    threadBox_ = new QSpinBox(optionsBox);
    threadBox_->setRange(1, 64);
    threadBox_->setSuffix(tr(" 线程（Rapfi 生效）"));
    form->addRow(tr("引擎线程数:"), threadBox_);
    hashBox_ = new QSpinBox(optionsBox);
    hashBox_->setRange(64, 8192);
    hashBox_->setSingleStep(64);
    hashBox_->setSuffix(tr(" MB（Rapfi 生效）"));
    form->addRow(tr("引擎哈希内存:"), hashBox_);
    ponderBox_ = new QCheckBox(tr("后台思考（ponder，仅 Rapfi 支持）"), optionsBox);
    form->addRow(QString(), ponderBox_);
    swap2Box_ = new QCheckBox(tr("Swap2 开局（自由规则；前三手后可选下/换色/加两子）"), optionsBox);
    form->addRow(QString(), swap2Box_);
    rifOpeningBox_ = new QCheckBox(tr("五手两打 / RIF 开局（连珠；26 定式 → 换色 → 双第五手二选一）"), optionsBox);
    form->addRow(QString(), rifOpeningBox_);
    soosorv8Box_ = new QCheckBox(tr("Soosorv-8 开局（连珠；26 定式 → 两次换色 → 最多 8 个第五手候选）"), optionsBox);
    form->addRow(QString(), soosorv8Box_);
    root->addWidget(optionsBox);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("开始"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
    root->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        persist();
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(freeRule_, &QRadioButton::toggled, this, &SetupDialog::updateRuleHint);
    connect(renjuRule_, &QRadioButton::toggled, this, &SetupDialog::updateRuleHint);
    connect(engineBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { updateRuleHint(); });

    reloadEngines();

    GameSetup defaults;
    setSetup(defaults);
}

void SetupDialog::reloadEngines()
{
    const QString previous = engineBox_->currentData().toString();
    engines_ = EngineRegistry::scan(EngineRegistry::defaultEngineDir());
    engineBox_->clear();
    for (const EngineEntry &e : engines_) {
        engineBox_->addItem(e.name, e.exePath);
    }
    if (engines_.isEmpty()) {
        engineHint_->setText(tr("程序目录下没有找到内置引擎（AIEngine 文件夹）。请确认打包完整。"));
        return;
    }
    const int idx = engineBox_->findData(previous);
    if (idx >= 0)
        engineBox_->setCurrentIndex(idx);
    updateRuleHint();
}

void SetupDialog::updateRuleHint()
{
    if (engines_.isEmpty())
        return;
    const QString name = engineBox_->currentText();
    QString hint = tr("当前引擎：%1").arg(name);
    if (renjuRule_->isChecked()) {
        hint += tr("　·　建议使用支持禁手的引擎（HForbid / Yixin），否则判罚可能与引擎判断不一致。");
    }
    engineHint_->setText(hint);
}

void SetupDialog::setSetup(const GameSetup &setup)
{
    (setup.rule == RuleSet::Renju ? renjuRule_ : freeRule_)->setChecked(true);
    (setup.humanStone == Stone::Black ? playBlack_ : playWhite_)->setChecked(true);
    timeoutBox_->setValue(setup.timeoutMs);
    coordsBox_->setChecked(setup.showCoordinates);
    forbiddenLosesBox_->setChecked(setup.forbiddenLoses);
    analysisBox_->setChecked(setup.analysisEnabled);
    swapBox_->setChecked(setup.swapRule);
    hintCheckBox_->setChecked(setup.hintCheck);
    threadBox_->setValue(setup.engineThreads);
    hashBox_->setValue(setup.engineHashMb);
    ponderBox_->setChecked(setup.ponder);
    swap2Box_->setChecked(setup.swap2);
    rifOpeningBox_->setChecked(setup.rifOpening);
    soosorv8Box_->setChecked(setup.soosorv8);
    const int oi = openingBox_->findData(setup.openingIndex);
    openingBox_->setCurrentIndex(oi >= 0 ? oi : 0);
    humanLimitBox_->setValue(setup.humanMoveLimitMs / 1000);

    const int idx = engineBox_->findData(setup.engineExe);
    if (idx >= 0)
        engineBox_->setCurrentIndex(idx);
    updateRuleHint();
}

GameSetup SetupDialog::setup() const
{
    GameSetup s;
    s.rule = renjuRule_->isChecked() ? RuleSet::Renju : RuleSet::FreeStyle;
    s.humanStone = playBlack_->isChecked() ? Stone::Black : Stone::White;
    s.engineExe = engineBox_->currentData().toString();
    s.timeoutMs = timeoutBox_->value();
    s.showCoordinates = coordsBox_->isChecked();
    s.forbiddenLoses = forbiddenLosesBox_->isChecked();
    s.analysisEnabled = analysisBox_->isChecked();
    s.swapRule = swapBox_->isChecked();
    s.hintCheck = hintCheckBox_->isChecked();
    s.engineThreads = threadBox_->value();
    s.engineHashMb = hashBox_->value();
    s.ponder = ponderBox_->isChecked();
    s.swap2 = swap2Box_->isChecked();
    s.rifOpening = rifOpeningBox_->isChecked();
    s.soosorv8 = soosorv8Box_->isChecked();
    s.openingIndex = openingBox_->currentData().toInt();
    s.humanMoveLimitMs = humanLimitBox_->value() * 1000;
    return s;
}

void SetupDialog::persist()
{
    QSettings settings;
    const GameSetup s = setup();
    settings.setValue(QStringLiteral("engine/exe"), s.engineExe);
    settings.setValue(QStringLiteral("game/rule"), static_cast<int>(s.rule));
    settings.setValue(QStringLiteral("game/humanStone"), static_cast<int>(s.humanStone));
    settings.setValue(QStringLiteral("game/timeoutMs"), s.timeoutMs);
    settings.setValue(QStringLiteral("ui/showCoordinates"), s.showCoordinates);
    settings.setValue(QStringLiteral("game/forbiddenLoses"), s.forbiddenLoses);
    settings.setValue(QStringLiteral("game/openingIndex"), s.openingIndex);
    settings.setValue(QStringLiteral("game/humanMoveLimitMs"), s.humanMoveLimitMs);
    settings.setValue(QStringLiteral("game/analysisEnabled"), s.analysisEnabled);
    settings.setValue(QStringLiteral("game/swapRule"), s.swapRule);
    settings.setValue(QStringLiteral("game/hintCheck"), s.hintCheck);
    settings.setValue(QStringLiteral("game/engineThreads"), s.engineThreads);
    settings.setValue(QStringLiteral("game/engineHashMb"), s.engineHashMb);
    settings.setValue(QStringLiteral("game/ponder"), s.ponder);
    settings.setValue(QStringLiteral("game/swap2"), s.swap2);
    settings.setValue(QStringLiteral("game/rifOpening"), s.rifOpening);
    settings.setValue(QStringLiteral("game/soosorv8"), s.soosorv8);
}

