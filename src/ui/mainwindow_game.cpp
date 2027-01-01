#include "ui/mainwindow.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QStatusBar>
#include <QTableWidget>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include <QInputDialog>

#include "ui/boardwidget.h"
#include "ui/matchdialog.h"
#include "core/openings.h"
#include "core/gamerecord.h"
#include "core/engineregistry.h"

using namespace gomoku;

namespace {
QString coordText(int x, int y)
{
    return QStringLiteral("%1%2").arg(QChar('A' + x)).arg(y + 1);
}
} // namespace

void MainWindow::beginGame(const GameSetup &setup)
{
    setup_ = setup;
    if (setup_.engineExe.isEmpty()) {
        QMessageBox::warning(this, tr("没有可用引擎"),
                             tr("程序目录下缺少内置引擎（AIEngine 文件夹），请确认打包完整。"));
        return;
    }

    engine_->abort();
    board_.reset();
    gameOver_ = false;
    thinking_ = false;
    engineSynced_ = false;
    engineRetries_ = 0;
    engineLog_->clear();
    stopHumanClock();
    analysisEngine_->abort();
    analysisActive_ = false;
    analysisCandidates_.clear();
    analysisTable_->setRowCount(0);
    boardWidget_->setCandidates({});
    reviewing_ = false;
    branchHistory_.clear();
    branchPly_.clear();
    reviewMoves_.clear();
    humanLimitMs_ = setup_.humanMoveLimitMs;
    swapRule_ = setup_.swapRule;
    swapAsked_ = false;
    swap2_ = setup_.swap2 && setup_.rule == RuleSet::FreeStyle;
    swap2Asked_ = false;
    swap2Adding_ = false;
    swap2Added_ = 0;
    rifOpening_ = setup_.rifOpening && setup_.rule == RuleSet::Renju;
    rifAsked_ = false;
    rifProposing_ = false;
    rifProposals_.clear();
    rifWhiteChoice_ = -1;
    soosorv8_ = setup_.soosorv8 && setup_.rule == RuleSet::Renju;
    soosorvFirstAsked_ = false;
    soosorvSecondAsked_ = false;
    soosorvProposing_ = false;
    soosorvGenerating_ = false;
    soosorvDone_ = false;
    soosorvN_ = 0;
    soosorvProposals_.clear();

    boardWidget_->setBoard(&board_);
    boardWidget_->setHumanStone(setup_.humanStone);
    boardWidget_->setRuleSet(setup_.rule);
    boardWidget_->setShowCoordinates(setup_.showCoordinates);
    boardWidget_->setForbiddenPoints({});
    boardWidget_->setDarkTheme(darkTheme_);
    boardWidget_->setBoardStyle(boardStyle_);
    boardWidget_->setRowOneAtBottom(rowOneAtBottom_);
    boardWidget_->resetTransientState();
    boardWidget_->setInteractive(false);
    highlightPoint_ = QPoint(-1, -1);
    lastEngineMs_ = -1;
    engineTimeSumMs_ = 0;
    engineMoveCount_ = 0;
    engineFouls_ = 0;
    againButton_->setVisible(false);
    saveAction_->setEnabled(false);
    resignAction_->setEnabled(false);
    updateWindowTitle();

    engine_->setOptions(engineOptions());
    engineLabel_->setText(tr("引擎：%1").arg(EngineRegistry::displayNameFor(setup_.engineExe)));

    // 指定开局（连珠 / Swap2 / 五手两打）：自动摆出前三手（黑1中心、白2、黑3）
    const int autoOpening = ((swap2_ || rifOpening_ || soosorv8_) && setup_.openingIndex < 0) ? 3 : setup_.openingIndex;
    if ((setup_.rule == RuleSet::Renju || swap2_ || rifOpening_ || soosorv8_) && autoOpening >= 0
        && autoOpening < static_cast<int>(allOpenings().size())) {
        const OpeningDef &d = allOpenings()[static_cast<size_t>(autoOpening)];
        board_.place(7, 7, Stone::Black);
        board_.place(7 + 1, 7 + (d.direct ? 0 : -1), Stone::White);
        board_.place(7 + d.dx, 7 + d.dy, Stone::Black);
    }

    updateMoveList();
    updateStatusUi();
    statusBar()->showMessage(tr("%1 · %2 · 每手 %3 毫秒")
                                 .arg(setup_.rule == RuleSet::Renju ? tr("连珠（有禁手）")
                                                                    : tr("自由规则（无禁手）"),
                                      setup_.humanStone == Stone::Black ? tr("你执黑先行")
                                                                        : tr("你执白后行"))
                                 .arg(setup_.timeoutMs));

    if (soosorv8_ && board_.moveCount() == 3) {
        if (setup_.humanStone == Stone::White) {
            boardWidget_->setInteractive(false);
            QTimer::singleShot(0, this, [this] { askSoosorvFirstSwap(); });
        } else {
            setThinking(true);
            engineSynced_ = false;
            askEngineMove();
        }
    } else if (rifOpening_ && board_.moveCount() == 3 && setup_.humanStone == Stone::White) {
        boardWidget_->setInteractive(false);
        QTimer::singleShot(0, this, [this] { askRifColorChoice(); });
    } else if (swap2_ && board_.moveCount() == 3 && setup_.humanStone == Stone::White) {
        boardWidget_->setInteractive(false);
        QTimer::singleShot(0, this, [this] { askSwap2Choice(); });
    } else if (isHumanTurn()) {
        boardWidget_->setInteractive(true);
        updateStatusUi();
        startHumanClock();
    } else {
        setThinking(true);
        engineSynced_ = false;
        askEngineMove();
    }
    refreshForbiddenHints();
}

void MainWindow::askSwap2Choice()
{
    if (gameOver_ || reviewing_ || !swap2_ || swap2Asked_ || board_.moveCount() != 3)
        return;
    swap2Asked_ = true;
    QMessageBox box(this);
    box.setWindowTitle(tr("Swap2 开局"));
    box.setText(tr("前三手已摆好。请选择你的开局决策："));
    QPushButton *playBtn = box.addButton(tr("继续执白（下第四手）"), QMessageBox::AcceptRole);
    QPushButton *swapBtn = box.addButton(tr("换色（改为执黑）"), QMessageBox::ActionRole);
    QPushButton *twoBtn = box.addButton(tr("加两子（白、黑各一）"), QMessageBox::ActionRole);
    box.addButton(QMessageBox::Cancel);
    box.exec();
    QPushButton *clicked = qobject_cast<QPushButton *>(box.clickedButton());
    if (clicked == playBtn) {
        boardWidget_->setInteractive(true);
        updateStatusUi();
        startHumanClock();
        return;
    }
    if (clicked == swapBtn) {
        setup_.humanStone = Stone::Black;
        boardWidget_->setHumanStone(Stone::Black);
        engine_->abort();
        engineSynced_ = false;
        boardWidget_->setInteractive(false);
        updateWindowTitle();
        updateStatusUi();
        askEngineMove();
        return;
    }
    if (clicked == twoBtn) {
        swap2Adding_ = true;
        swap2Added_ = 0;
        stopHumanClock();
        statusBar()->showMessage(tr("Swap2：请依次落两子（先白后黑）"));
        boardWidget_->setInteractive(true);
        updateStatusUi();
        return;
    }
    boardWidget_->setInteractive(true);
    updateStatusUi();
}

bool MainWindow::placeSwap2AddedStone(int x, int y)
{
    if (!swap2Adding_ || swap2Added_ < 0 || swap2Added_ > 1 || !board_.isEmpty(x, y))
        return false;
    const Stone stone = (swap2Added_ == 0) ? Stone::White : Stone::Black;
    if (!placeMove(x, y, stone))
        return false;
    if (gameOver_) {
        swap2Adding_ = false;
        return true;
    }
    ++swap2Added_;
    if (swap2Added_ == 1) {
        statusBar()->showMessage(tr("Swap2：再落一子黑棋"));
    } else {
        swap2Adding_ = false;
        boardWidget_->setInteractive(true);
        updateStatusUi();
        startHumanClock();
    }
    return true;
}

EngineOptions MainWindow::engineOptions() const
{
    EngineOptions opt;
    opt.exePath = setup_.engineExe;
    opt.rule = setup_.rule;
    opt.engineIsBlack = engineIsBlack();
    opt.timeoutTurnMs = setup_.timeoutMs;
    opt.boardSize = board_.size();
    opt.threads = setup_.engineThreads;
    opt.hashMb = setup_.engineHashMb;
    opt.ponder = setup_.ponder;
    return opt;
}

Stone MainWindow::sideToMove() const
{
    return (board_.moveCount() % 2 == 0) ? Stone::Black : Stone::White;
}

bool MainWindow::isHumanTurn() const
{
    return !gameOver_ && sideToMove() == setup_.humanStone;
}

void MainWindow::onPointClicked(int x, int y)
{
    if (reviewing_) {
        createVariation(x, y);
        return;
    }
    if (swap2Adding_) {
        placeSwap2AddedStone(x, y);
        return;
    }
    playHumanMove(x, y);
}

bool MainWindow::createVariation(int x, int y)
{
    if (!reviewing_ || !board_.isEmpty(x, y))
        return false;
    const Stone stone = sideToMove();
    Board probe = board_;
    probe.place(x, y, stone);
    const MoveResult r = judgeMove(probe, x, y, setup_.rule);
    if (r.forbidden) {
        statusBar()->showMessage(tr("禁手点，不能作为变招"), 3000);
        return false;
    }
    branchHistory_.append(reviewMoves_);
    branchPly_.append(reviewPly_);
    reviewMoves_.resize(reviewPly_);
    reviewMoves_.push_back(Move{x, y, stone});
    variations_.append(reviewMoves_);
    setReviewPly(reviewPly_ + 1);
    statusBar()->showMessage(tr("已创建变招：第 %1 手 %2").arg(reviewPly_).arg(coordText(x, y)), 4000);
    return true;
}

bool MainWindow::placeMove(int x, int y, Stone stone)
{
    if (!board_.place(x, y, stone))
        return false;

    const MoveResult result = judgeMove(board_, x, y, setup_.rule);
    updateMoveList();
    refreshForbiddenHints();
    updateWindowTitle();
    if (soundOn_)
        QApplication::beep();

    if (result.forbidden) {
        finishGame(result.winner, tr("%1 判负：%2").arg(stoneName(stone), result.reason),
                   result.line);
        return true;
    }
    if (result.gameOver) {
        finishGame(result.winner, result.reason, result.line);
        return true;
    }

    updateStatusUi();
    if (rifOpening_ || soosorv8_) {
        QTimer::singleShot(0, this, [this] {
            if (rifOpening_)
                checkRifStage();
            if (soosorv8_)
                checkSoosorvStage();
        });
    }
    // 失误提示：若此前有分析结果，比较人类落子与引擎推荐
    if (stone == setup_.humanStone && setup_.hintCheck && analysisCandidates_.contains(1)) {
        const auto best = analysisCandidates_.value(1);
        const QString bestMove = best.second.split(QLatin1Char(' '), Qt::SkipEmptyParts).value(0);
        int bx = -1;
        int by = -1;
        if (EngineClient::parseCoordToken(bestMove, &bx, &by) && (bx != x || by != y)) {
            statusBar()->showMessage(tr("提示：引擎更推荐 %1（评分 %2）").arg(bestMove).arg(best.first), 6000);
            logEngine(tr("[提示] 引擎推荐 %1（评分 %2），你下的是 %3").arg(bestMove).arg(best.first).arg(coordText(x, y)));
        }
        analysisCandidates_.clear();
        analysisTable_->setRowCount(0);
        boardWidget_->setCandidates({});
    }
    if (setup_.analysisEnabled && !gameOver_ && !reviewing_ && !swap2Adding_) {
        QTimer::singleShot(250, this, [this] {
            if (!gameOver_ && !thinking_ && !reviewing_)
                analyzePosition();
        });
    }
    return true;
}

void MainWindow::askEngineMove()
{
    stopHumanClock();
    if (gameOver_ || (!engineIsBlack() && isHumanTurn()))
        return;

    engine_->setOptions(engineOptions());
    setThinking(true);

    if (board_.moveCount() == 0) {
        engineSynced_ = true;
        if (!engine_->startNewGame())
            handleEngineFault(tr("引擎启动失败"));
        return;
    }
    if (!engineSynced_) {
        if (!engine_->syncPosition(board_)) {
            handleEngineFault(tr("无法同步局面到引擎"));
            return;
        }
        engineSynced_ = true;
        return;
    }
    const QPoint last = board_.lastPoint();
    engine_->playOpponentMove(last.x(), last.y());
}

void MainWindow::onEngineMove(int x, int y)
{
    const qint64 elapsed = thinkElapsed_.isValid() ? thinkElapsed_.elapsed() : -1;
    setThinking(false);
    if (gameOver_)
        return;

    const Stone engineStone = engineIsBlack() ? Stone::Black : Stone::White;
    if (!board_.inBounds(x, y) || !board_.isEmpty(x, y)) {
        handleEngineFault(tr("引擎返回了非法坐标 %1,%2").arg(x).arg(y));
        return;
    }

    if (setup_.rule == RuleSet::Renju && engineStone == Stone::Black) {
        Board probe = board_;
        probe.place(x, y, Stone::Black);
        QString reason;
        if (isForbiddenBlackMove(probe, x, y, &reason)) {
            ++engineFouls_;
            board_.place(x, y, Stone::Black);
            updateMoveList();
            finishGame(Stone::White, tr("引擎走禁手（%1），判黑负").arg(reason), {});
            return;
        }
    }

    engineRetries_ = 0;
    lastEngineMs_ = elapsed;
    if (elapsed >= 0) {
        engineTimeSumMs_ += elapsed;
        ++engineMoveCount_;
    }
    if (elapsed >= 0)
        logEngine(tr("落子 %1（用时 %2 s）").arg(coordText(x, y)).arg(elapsed / 1000.0, 0, 'f', 2));
    if (!placeMove(x, y, engineStone))
        return;
    if (gameOver_)
        return;

    boardWidget_->setInteractive(true);
    updateStatusUi();
}

void MainWindow::onEngineInfo(const QString &text)
{
    logEngine(text);
}

void MainWindow::onEngineFailed(const QString &message)
{
    logEngine(tr("[错误] %1").arg(message));
}

void MainWindow::onEngineTimeout()
{
    handleEngineFault(tr("引擎思考超时"));
}

void MainWindow::handleEngineFault(const QString &text)
{
    setThinking(false);
    engine_->abort();
    engineSynced_ = false;
    logEngine(tr("[故障] %1").arg(text));
    statusBar()->showMessage(text, 6000);

    if (gameOver_)
        return;

    if (++engineRetries_ > 2) {
        QMessageBox::warning(this, tr("引擎异常"),
                             tr("%1。引擎连续失败，已禁用该引擎；请按 Ctrl+N 新开一局并更换引擎。").arg(text));
        engineRetries_ = 0;
        gameOver_ = true;
        boardWidget_->setInteractive(false);
        statusLabel_->setText(tr("引擎不可用"));
        detailLabel_->setText(text);
        logEngine(tr("[禁用] 引擎连续失败，已禁用该引擎"));
        return;
    }
    if (!isHumanTurn())
        askEngineMove();
    else
        boardWidget_->setInteractive(true);
}

void MainWindow::undoMove()
{
    if (reviewing_) {
        if (branchHistory_.isEmpty())
            return;
        reviewMoves_ = branchHistory_.takeLast();
        const int ply = branchPly_.isEmpty() ? 0 : branchPly_.takeLast();
        setReviewPly(ply);
        updateReviewUi();
        statusBar()->showMessage(tr("已返回上一变招"), 3000);
        return;
    }
    if (board_.moveCount() == 0)
        return;

    engine_->abort();
    engineSynced_ = false;
    setThinking(false);
    analysisEngine_->abort();
    analysisActive_ = false;
    analysisCandidates_.clear();
    analysisTable_->setRowCount(0);
    boardWidget_->setCandidates({});
    stopHumanClock();

    int popped = 0;
    while (board_.moveCount() > 0 && popped < 2) {
        board_.pop();
        ++popped;
        if (isHumanTurn() && !gameOver_)
            break;
    }

    gameOver_ = false;
    boardWidget_->setWinningLine({});
    boardWidget_->setResultOverlay(QString(), false);
    boardWidget_->setHighlightPoint(QPoint(-1, -1));
    highlightPoint_ = QPoint(-1, -1);
    againButton_->setVisible(false);
    lastEngineMs_ = -1;
    saveAction_->setEnabled(board_.moveCount() > 0);
    resignAction_->setEnabled(board_.moveCount() > 0);
    updateWindowTitle();
    boardWidget_->setInteractive(isHumanTurn());
    updateMoveList();
    updateStatusUi();
    refreshForbiddenHints();

    if (!isHumanTurn() && !gameOver_)
        askEngineMove();
}

void MainWindow::resignGame()
{
    if (gameOver_ || board_.moveCount() == 0)
        return;
    if (QMessageBox::question(this, tr("认输"), tr("确定要认输吗？")) != QMessageBox::Yes)
        return;
    finishGame(opponentOf(setup_.humanStone), tr("你选择认输"), {});
}

void MainWindow::finishGame(Stone winner, const QString &text, const std::vector<QPoint> &line)
{
    gameOver_ = true;
    thinking_ = false;
    thinkTimer_->stop();
    stopHumanClock();
    analysisEngine_->abort();
    analysisActive_ = false;
    engine_->abort();
    engineSynced_ = false;
    boardWidget_->setInteractive(false);
    boardWidget_->setWinningLine(line);

    const bool humanWon = winner == setup_.humanStone;
    if (soundOn_)
        QApplication::beep();
    recordStat(humanWon);
    {
        QSettings st;
        QStringList hist = st.value(QStringLiteral("history/recent")).toStringList();
        hist.prepend(QStringLiteral("%1 | %2 | %3 | %4 手 | 你%5")
                         .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")))
                         .arg(EngineRegistry::displayNameFor(setup_.engineExe),
                              setup_.humanStone == Stone::Black ? tr("执黑") : tr("执白"))
                         .arg(board_.moveCount())
                         .arg(humanWon ? tr("胜") : tr("负")));
        while (hist.size() > 200)
            hist.removeLast();
        st.setValue(QStringLiteral("history/recent"), hist);
    }
    boardWidget_->setResultOverlay(humanWon ? tr("你赢了") : tr("你输了"), humanWon);
    againButton_->setVisible(true);
    saveAction_->setEnabled(board_.moveCount() > 0);
    resignAction_->setEnabled(false);
    updateWindowTitle();
    statusLabel_->setText(humanWon ? tr("你赢了") : tr("你输了"));
    statusLabel_->setStyleSheet(QStringLiteral("font-size:19px;font-weight:600;color:%1;")
                                    .arg(humanWon ? QStringLiteral("#2fbf6f") : QStringLiteral("#d8453f")));
    detailLabel_->setText(text);
    statusBar()->showMessage(text);
    logEngine(tr("[结果] %1").arg(text));
}

void MainWindow::setThinking(bool thinking)
{
    thinking_ = thinking;
    if (stopAct_)
        stopAct_->setEnabled(thinking);
    if (thinking) {
        stopHumanClock();
        boardWidget_->setInteractive(false);
        thinkElapsed_.start();
        thinkTimer_->start();
        updateThinkingLabel();
    } else {
        thinkTimer_->stop();
        updateStatusUi();
        if (isHumanTurn() && !gameOver_)
            startHumanClock();
        else
            stopHumanClock();
    }
}

void MainWindow::updateThinkingLabel()
{
    if (!thinking_ || gameOver_)
        return;
    const qint64 ms = thinkElapsed_.elapsed();
    statusLabel_->setText(tr("引擎思考中… %1 s").arg(ms / 1000.0, 0, 'f', 1));
    statusLabel_->setStyleSheet(QStringLiteral("font-size:19px;font-weight:600;color:#b7791f;"));
    detailLabel_->setText(tr("引擎：%1 · 时限 %2 ms")
                              .arg(EngineRegistry::displayNameFor(setup_.engineExe))
                              .arg(setup_.timeoutMs));
}

void MainWindow::updateStatusUi()
{
    if (gameOver_)
        return;

    statusLabel_->setStyleSheet(QStringLiteral("font-size:19px;font-weight:600;color:%1;")
                                    .arg(isHumanTurn() ? QStringLiteral("#1f6feb")
                                                       : QStringLiteral("#b7791f")));
    if (isHumanTurn())
        statusLabel_->setText(tr("你的回合（执%1）").arg(stoneName(setup_.humanStone)));
    else
        statusLabel_->setText(tr("引擎回合（执%1）").arg(stoneName(opponentOf(setup_.humanStone))));

    QString detail = tr("第 %1 手 · %2 · 时限 %3 ms")
                         .arg(board_.moveCount() + 1)
                         .arg(setup_.rule == RuleSet::Renju ? tr("连珠") : tr("自由"))
                         .arg(setup_.timeoutMs);
    if (lastEngineMs_ >= 0)
        detail += tr(" · 引擎上手 %1 s").arg(lastEngineMs_ / 1000.0, 0, 'f', 2);
    const OpeningInfo oi = recognizeOpening(board_.history());
    if (oi.valid)
        detail += tr(" · 开局 %1").arg(oi.label());
    if (board_.moveCount() == 0 && isHumanTurn() && setup_.rule == RuleSet::Renju)
        detail += tr(" · 建议首手：天元 %1").arg(coordText(7, 7));
    if (humanLimitMs_ > 0 && isHumanTurn() && humanElapsed_.isValid()) {
        const qint64 left = qMax<qint64>(0, humanLimitMs_ - humanElapsed_.elapsed());
        detail += tr(" · 剩余 %1 s").arg(left / 1000);
    }
    detailLabel_->setText(detail);

    // 三手交换：人类执白时，前三手后询问是否交换执子
    if (swapRule_ && !swap2_ && !swapAsked_ && setup_.rule == RuleSet::Renju
        && setup_.humanStone == Stone::White && board_.moveCount() == 3 && isHumanTurn()) {
        swapAsked_ = true;
        QTimer::singleShot(0, this, [this] {
            if (gameOver_ || reviewing_)
                return;
            if (QMessageBox::question(this, tr("三手交换"), tr("前三手已下完，是否交换执子（改为执黑）？"))
                == QMessageBox::Yes) {
                setup_.humanStone = Stone::Black;
                boardWidget_->setHumanStone(Stone::Black);
                engine_->abort();
                engineSynced_ = false;
                boardWidget_->setInteractive(false);
                updateStatusUi();
                askEngineMove();
            }
        });
    }
}

void MainWindow::updateMoveList()
{
    const auto &history = board_.history();
    const int rows = (static_cast<int>(history.size()) + 1) / 2;
    moveTable_->setRowCount(rows);

    int blackMove = 0;
    int whiteMove = 0;
    for (int r = 0; r < rows; ++r) {
        auto *numItem = new QTableWidgetItem(QString::number(r + 1));
        numItem->setForeground(QColor(0x6b, 0x72, 0x80));
        moveTable_->setItem(r, 0, numItem);
        for (int c = 1; c <= 2; ++c) {
            const int idx = r * 2 + (c - 1);
            if (idx >= static_cast<int>(history.size())) {
                moveTable_->setItem(r, c, new QTableWidgetItem(QString()));
                continue;
            }
            const Move &m = history[static_cast<size_t>(idx)];
            auto *item = new QTableWidgetItem(coordText(m.x, m.y));
            item->setTextAlignment(Qt::AlignCenter);
            moveTable_->setItem(r, c, item);
            if (m.stone == Stone::Black)
                ++blackMove;
            else
                ++whiteMove;
        }
    }
    if (rows > 0)
        moveTable_->scrollToBottom();
    Q_UNUSED(blackMove);
    Q_UNUSED(whiteMove);
    if (saveAction_)
        saveAction_->setEnabled(!history.empty());
    if (resignAction_ && !gameOver_)
        resignAction_->setEnabled(!history.empty());
}

void MainWindow::refreshForbiddenHints()
{
    QSet<int> points;
    if (setup_.rule == RuleSet::Renju && setup_.humanStone == Stone::Black && !gameOver_
        && isHumanTurn()) {
        Board probe = board_;
        const int n = board_.size();
        for (int y = 0; y < n; ++y) {
            for (int x = 0; x < n; ++x) {
                if (!board_.isEmpty(x, y))
                    continue;
                probe.place(x, y, Stone::Black);
                if (isForbiddenBlackMove(probe, x, y))
                    points.insert(y * 100 + x);
                probe.pop();
            }
        }
    }
    boardWidget_->setForbiddenPoints(points);
}

void MainWindow::logEngine(const QString &text)
{
    if (text.isEmpty())
        return;
    engineLog_->appendPlainText(text);
}

void MainWindow::onHoverChanged(int x, int y)
{
    if (x < 0 || y < 0) {
        hoverLabel_->setText(tr("坐标：—"));
        return;
    }
    QString suffix;
    if (setup_.rule == RuleSet::Renju && !gameOver_ && isHumanTurn()
        && setup_.humanStone == Stone::Black && board_.isEmpty(x, y)) {
        Board probe = board_;
        probe.place(x, y, Stone::Black);
        QString reason;
        if (isForbiddenBlackMove(probe, x, y, &reason))
            suffix = tr("（禁手：%1）").arg(reason);
    }
    hoverLabel_->setText(tr("坐标：%1%2").arg(coordText(x, y), suffix));
}

void MainWindow::onMoveRowClicked(int row, int column)
{
    const int idx = row * 2 + (column == 2 ? 1 : 0);
    if (idx < 0 || idx >= board_.moveCount())
        return;
    const Move &m = board_.history()[static_cast<size_t>(idx)];
    highlightPoint_ = QPoint(m.x, m.y);
    boardWidget_->setHighlightPoint(highlightPoint_);
    statusBar()->showMessage(
        tr("第 %1 手：%2 %3").arg(idx + 1).arg(stoneName(m.stone), coordText(m.x, m.y)), 4000);
}

void MainWindow::updateWindowTitle()
{
    if (board_.moveCount() == 0 && !gameOver_) {
        setWindowTitle(tr("五子棋训练器"));
        return;
    }
    setWindowTitle(tr("五子棋训练器 — %1 · %2 · %3")
                       .arg(setup_.rule == RuleSet::Renju ? tr("连珠") : tr("自由规则"),
                            setup_.humanStone == Stone::Black ? tr("你执黑") : tr("你执白"),
                            EngineRegistry::displayNameFor(setup_.engineExe)));
}

