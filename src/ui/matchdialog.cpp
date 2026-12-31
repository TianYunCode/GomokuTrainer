#include "ui/matchdialog.h"

#include <QComboBox>
#include <QCheckBox>
#include <QDateTime>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace gomoku {

MatchDialog::MatchDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("引擎对战"));
    setMinimumSize(720, 480);

    auto *root = new QVBoxLayout(this);
    auto *top = new QHBoxLayout;

    top->addWidget(new QLabel(tr("引擎 A:"), this));
    engineA_ = new QComboBox(this);
    top->addWidget(engineA_, 1);
    top->addWidget(new QLabel(tr("引擎 B:"), this));
    engineB_ = new QComboBox(this);
    top->addWidget(engineB_, 1);

    const QVector<EngineEntry> engines = EngineRegistry::scan(EngineRegistry::defaultEngineDir());
    for (const EngineEntry &e : engines) {
        engineA_->addItem(e.name, e.exePath);
        engineB_->addItem(e.name, e.exePath);
    }
    if (engineB_->count() > 1)
        engineB_->setCurrentIndex(1);

    root->addLayout(top);

    auto *opts = new QHBoxLayout;
    opts->addWidget(new QLabel(tr("局数:"), this));
    gamesBox_ = new QSpinBox(this);
    gamesBox_->setRange(1, 100);
    gamesBox_->setValue(2);
    opts->addWidget(gamesBox_);
    opts->addWidget(new QLabel(tr("每手时限(ms):"), this));
    timeoutBox_ = new QSpinBox(this);
    timeoutBox_->setRange(100, 60000);
    timeoutBox_->setSingleStep(100);
    timeoutBox_->setValue(1000);
    opts->addWidget(timeoutBox_);
    opts->addWidget(new QLabel(tr("规则:"), this));
    ruleBox_ = new QComboBox(this);
    ruleBox_->addItem(tr("连珠（有禁手）"), static_cast<int>(RuleSet::Renju));
    ruleBox_->addItem(tr("自由规则（无禁手）"), static_cast<int>(RuleSet::FreeStyle));
    opts->addWidget(ruleBox_);
    roundRobinBox_ = new QCheckBox(tr("循环赛（全部内置引擎两两对战）"), this);
    opts->addWidget(roundRobinBox_);
    startBtn_ = new QPushButton(tr("开始"), this);
    stopBtn_ = new QPushButton(tr("停止"), this);
    stopBtn_->setEnabled(false);
    opts->addWidget(startBtn_);
    opts->addWidget(stopBtn_);
    root->addLayout(opts);

    progress_ = new QLabel(tr("选择两个引擎后点击“开始”，黑白轮换各下一局。"), this);
    progress_->setWordWrap(true);
    root->addWidget(progress_);

    table_ = new QTableWidget(0, 6, this);
    table_->setHorizontalHeaderLabels({tr("局"), tr("黑"), tr("白"), tr("胜者"), tr("原因"), tr("手数")});
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->verticalHeader()->setVisible(false);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    root->addWidget(table_, 1);

    black_ = new EngineClient(this);
    white_ = new EngineClient(this);
    connect(black_, &EngineClient::moveReady, this, &MatchDialog::onBlackMove);
    connect(white_, &EngineClient::moveReady, this, &MatchDialog::onWhiteMove);
    connect(black_, &EngineClient::timeout, this, &MatchDialog::onBlackTimeout);
    connect(white_, &EngineClient::timeout, this, &MatchDialog::onWhiteTimeout);
    connect(black_, &EngineClient::failed, this, [this](const QString &) {
        if (running_ && !gameOver_ && !expectingWhite_)
            finishGame(Stone::White, tr("黑方引擎异常"));
    });
    connect(white_, &EngineClient::failed, this, [this](const QString &) {
        if (running_ && !gameOver_ && expectingWhite_)
            finishGame(Stone::Black, tr("白方引擎异常"));
    });

    connect(startBtn_, &QPushButton::clicked, this, &MatchDialog::startMatch);
    connect(stopBtn_, &QPushButton::clicked, this, &MatchDialog::stopMatch);
}

MatchDialog::~MatchDialog()
{
    running_ = false;
    black_->abort();
    white_->abort();
}

void MatchDialog::startMatch()
{
    if (running_)
        return;
    if (engineA_->currentData().toString().isEmpty() || engineB_->currentData().toString().isEmpty()) {
        progress_->setText(tr("没有可用引擎。"));
        return;
    }
    exeA_ = engineA_->currentData().toString();
    exeB_ = engineB_->currentData().toString();
    nameA_ = engineA_->currentText();
    nameB_ = engineB_->currentText();
    rule_ = static_cast<RuleSet>(ruleBox_->currentData().toInt());
    timeoutMs_ = timeoutBox_->value();
    totalGames_ = gamesBox_->value();
    schedule_.clear();
    if (roundRobinBox_->isChecked()) {
        const QVector<EngineEntry> all = EngineRegistry::scan(EngineRegistry::defaultEngineDir());
        if (all.size() < 2) {
            progress_->setText(tr("循环赛至少需要 2 个内置引擎。"));
            return;
        }
        const int perPair = totalGames_;
        for (int i = 0; i < all.size(); ++i) {
            for (int j = i + 1; j < all.size(); ++j) {
                for (int g = 0; g < perPair; ++g) {
                    MatchGame mg;
                    mg.aIsBlack = (g % 2 == 0);
                    mg.nameA = all[i].name;
                    mg.nameB = all[j].name;
                    mg.blackExe = mg.aIsBlack ? all[i].exePath : all[j].exePath;
                    mg.whiteExe = mg.aIsBlack ? all[j].exePath : all[i].exePath;
                    mg.blackName = mg.aIsBlack ? all[i].name : all[j].name;
                    mg.whiteName = mg.aIsBlack ? all[j].name : all[i].name;
                    schedule_.append(mg);
                }
            }
        }
        totalGames_ = schedule_.size();
    } else {
        for (int g = 0; g < totalGames_; ++g) {
            MatchGame mg;
            mg.aIsBlack = (g % 2 == 0);
            mg.nameA = nameA_;
            mg.nameB = nameB_;
            mg.blackExe = mg.aIsBlack ? exeA_ : exeB_;
            mg.whiteExe = mg.aIsBlack ? exeB_ : exeA_;
            mg.blackName = mg.aIsBlack ? nameA_ : nameB_;
            mg.whiteName = mg.aIsBlack ? nameB_ : nameA_;
            schedule_.append(mg);
        }
    }
    currentGame_ = 0;
    aWins_ = bWins_ = draws_ = 0;
    table_->setRowCount(0);
    running_ = true;
    startBtn_->setEnabled(false);
    stopBtn_->setEnabled(true);
    startGame();
}

void MatchDialog::stopMatch()
{
    running_ = false;
    black_->abort();
    white_->abort();
    startBtn_->setEnabled(true);
    stopBtn_->setEnabled(false);
    progress_->setText(tr("已停止。"));
}

void MatchDialog::startGame()
{
    if (!running_)
        return;
    if (currentGame_ >= totalGames_) {
        running_ = false;
        startBtn_->setEnabled(true);
        stopBtn_->setEnabled(false);
        if (roundRobinBox_->isChecked())
            progress_->setText(tr("循环赛完成 %1 局（含和棋 %2）。").arg(totalGames_).arg(draws_));
        else
            progress_->setText(tr("完成 %1 局：A %2 胜，B %3 胜，和 %4")
                                   .arg(totalGames_).arg(aWins_).arg(bWins_).arg(draws_));
        emit matchFinished();
        return;
    }
    board_.reset();
    gameOver_ = false;
    expectingWhite_ = false;
    gameStartMs_ = QDateTime::currentMSecsSinceEpoch();

    const MatchGame &mg = schedule_.at(currentGame_);
    const QString blackExe = mg.blackExe;
    const QString whiteExe = mg.whiteExe;
    const QString blackName = mg.blackName;
    const QString whiteName = mg.whiteName;

    EngineOptions bo;
    bo.exePath = blackExe;
    bo.rule = rule_;
    bo.engineIsBlack = true;
    bo.timeoutTurnMs = timeoutMs_;
    black_->setOptions(bo);

    EngineOptions wo;
    wo.exePath = whiteExe;
    wo.rule = rule_;
    wo.engineIsBlack = false;
    wo.timeoutTurnMs = timeoutMs_;
    white_->setOptions(wo);

    progress_->setText(tr("第 %1 / %2 局：黑 %3 对 白 %4")
                           .arg(currentGame_ + 1).arg(totalGames_).arg(blackName, whiteName));
    if (!black_->startNewGame()) {
        finishGame(Stone::White, tr("黑方引擎启动失败"));
        return;
    }
    if (!white_->startNewGame()) {
        finishGame(Stone::Black, tr("白方引擎启动失败"));
        return;
    }
}

void MatchDialog::onBlackMove(int x, int y)
{
    if (!running_ || gameOver_ || expectingWhite_)
        return;
    if (!board_.isEmpty(x, y)) {
        finishGame(Stone::White, tr("黑方非法落子"));
        return;
    }
    board_.place(x, y, Stone::Black);
    const MoveResult r = judgeMove(board_, x, y, rule_);
    if (r.gameOver) {
        finishGame(r.winner, r.forbidden ? tr("黑方禁手") : tr("五连"));
        return;
    }
    expectingWhite_ = true;
    white_->playOpponentMove(x, y);
}

void MatchDialog::onWhiteMove(int x, int y)
{
    if (!running_ || gameOver_ || !expectingWhite_)
        return;
    if (!board_.isEmpty(x, y)) {
        finishGame(Stone::Black, tr("白方非法落子"));
        return;
    }
    board_.place(x, y, Stone::White);
    const MoveResult r = judgeMove(board_, x, y, rule_);
    if (r.gameOver) {
        finishGame(r.winner, tr("五连"));
        return;
    }
    expectingWhite_ = false;
    black_->playOpponentMove(x, y);
}

void MatchDialog::onBlackTimeout()
{
    if (running_ && !gameOver_ && !expectingWhite_)
        finishGame(Stone::White, tr("黑方超时"));
}

void MatchDialog::onWhiteTimeout()
{
    if (running_ && !gameOver_ && expectingWhite_)
        finishGame(Stone::Black, tr("白方超时"));
}

void MatchDialog::finishGame(Stone winner, const QString &reason)
{
    if (gameOver_)
        return;
    gameOver_ = true;
    black_->abort();
    white_->abort();

    const MatchGame &mg = schedule_.at(currentGame_);
    const bool aIsBlack = mg.aIsBlack;
    const QString blackName = mg.blackName;
    const QString whiteName = mg.whiteName;
    QString winName;
    if (winner == Stone::Black) {
        winName = blackName;
        if (aIsBlack) ++aWins_; else ++bWins_;
    } else if (winner == Stone::White) {
        winName = whiteName;
        if (!aIsBlack) ++aWins_; else ++bWins_;
    } else {
        winName = tr("和棋");
        ++draws_;
    }
    appendResult(blackName, whiteName, winName, reason, board_.moveCount(),
                 QDateTime::currentMSecsSinceEpoch() - gameStartMs_);
    ++currentGame_;
    QTimer::singleShot(30, this, [this] { startGame(); });
}

void MatchDialog::appendResult(const QString &black, const QString &white, const QString &winner,
                               const QString &reason, int plies, qint64 ms)
{
    const int row = table_->rowCount();
    table_->insertRow(row);
    table_->setItem(row, 0, new QTableWidgetItem(QString::number(currentGame_ + 1)));
    table_->setItem(row, 1, new QTableWidgetItem(black));
    table_->setItem(row, 2, new QTableWidgetItem(white));
    table_->setItem(row, 3, new QTableWidgetItem(winner));
    table_->setItem(row, 4, new QTableWidgetItem(QStringLiteral("%1（%2s）").arg(reason).arg(ms / 1000.0, 0, 'f', 1)));
    table_->setItem(row, 5, new QTableWidgetItem(QString::number(plies)));
}

void MatchDialog::startProgrammatic(const QString &exeA, const QString &exeB, int games, int timeoutMs,
                                    RuleSet rule)
{
    int ia = engineA_->findData(exeA);
    int ib = engineB_->findData(exeB);
    if (ia >= 0) engineA_->setCurrentIndex(ia);
    if (ib >= 0) engineB_->setCurrentIndex(ib);
    gamesBox_->setValue(games);
    timeoutBox_->setValue(timeoutMs);
    ruleBox_->setCurrentIndex(rule == RuleSet::Renju ? 0 : 1);
    startMatch();
}

} // namespace gomoku

