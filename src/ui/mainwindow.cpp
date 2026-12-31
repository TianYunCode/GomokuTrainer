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

#include "ui/boardwidget.h"

using namespace gomoku;

namespace {

QString coordText(int x, int y)
{
    return QStringLiteral("%1%2").arg(QChar('A' + x)).arg(y + 1);
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    engine_ = new EngineClient(this);
    connect(engine_, &EngineClient::moveReady, this, &MainWindow::onEngineMove);
    connect(engine_, &EngineClient::info, this, &MainWindow::onEngineInfo);
    connect(engine_, &EngineClient::failed, this, &MainWindow::onEngineFailed);
    connect(engine_, &EngineClient::timeout, this, &MainWindow::onEngineTimeout);
    connect(engine_, &EngineClient::thinking, this, [this] { setThinking(true); });

    buildUi();
    loadSetup();
}

MainWindow::~MainWindow() = default;

void MainWindow::buildUi()
{
    setWindowTitle(tr("五子棋训练器"));
    resize(1080, 780);

    auto *central = new QWidget(this);
    auto *root = new QHBoxLayout(central);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(10);

    boardWidget_ = new BoardWidget(central);
    boardWidget_->setBoard(&board_);
    connect(boardWidget_, &BoardWidget::pointClicked, this, &MainWindow::onPointClicked);
    connect(boardWidget_, &BoardWidget::hoverChanged, this, &MainWindow::onHoverChanged);
    root->addWidget(boardWidget_, 1);

    auto *panel = new QWidget(central);
    panel->setFixedWidth(310);
    auto *panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(0, 0, 0, 0);
    panelLayout->setSpacing(8);

    auto *statusBox = new QGroupBox(tr("状态"), panel);
    auto *statusLayout = new QVBoxLayout(statusBox);
    statusLabel_ = new QLabel(tr("尚未开始"), statusBox);
    statusLabel_->setStyleSheet(QStringLiteral("font-size:19px;font-weight:600;color:#1f6feb;"));
    statusLabel_->setWordWrap(true);
    detailLabel_ = new QLabel(QString(), statusBox);
    detailLabel_->setStyleSheet(QStringLiteral("color:#6b7280;"));
    detailLabel_->setWordWrap(true);
    statusLayout->addWidget(statusLabel_);
    statusLayout->addWidget(detailLabel_);
    againButton_ = new QPushButton(tr("再来一局"), statusBox);
    againButton_->setVisible(false);
    againButton_->setCursor(Qt::PointingHandCursor);
    againButton_->setToolTip(tr("用同样的设置再来一局（Ctrl+R）"));
    connect(againButton_, &QPushButton::clicked, this, [this] { restartCurrent(); });
    statusLayout->addWidget(againButton_);
    panelLayout->addWidget(statusBox);

    auto *moveBox = new QGroupBox(tr("棋谱"), panel);
    auto *moveLayout = new QVBoxLayout(moveBox);
    moveTable_ = new QTableWidget(0, 3, moveBox);
    moveTable_->setHorizontalHeaderLabels({tr("手"), tr("黑"), tr("白")});
    moveTable_->verticalHeader()->setVisible(false);
    moveTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    moveTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    moveTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    moveTable_->setSelectionBehavior(QAbstractItemView::SelectItems);
    moveTable_->setCursor(Qt::PointingHandCursor);
    moveTable_->setToolTip(tr("点击任意一手，可在棋盘上高亮该落子点"));
    moveTable_->setShowGrid(false);
    connect(moveTable_, &QTableWidget::cellClicked, this, &MainWindow::onMoveRowClicked);
    moveLayout->addWidget(moveTable_);
    panelLayout->addWidget(moveBox, 1);

    auto *logBox = new QGroupBox(tr("引擎输出"), panel);
    auto *logLayout = new QVBoxLayout(logBox);
    engineLabel_ = new QLabel(QString(), logBox);
    engineLabel_->setStyleSheet(QStringLiteral("color:#6b7280;"));
    engineLabel_->setWordWrap(true);
    engineLog_ = new QPlainTextEdit(logBox);
    engineLog_->setReadOnly(true);
    engineLog_->setMaximumBlockCount(400);
    engineLog_->setFixedHeight(130);
    logLayout->addWidget(engineLabel_);
    logLayout->addWidget(engineLog_);
    panelLayout->addWidget(logBox);

    root->addWidget(panel);
    setCentralWidget(central);

    auto *gameMenu = menuBar()->addMenu(tr("对局(&G)"));
    auto *viewMenu = menuBar()->addMenu(tr("视图(&V)"));
    auto *helpMenu = menuBar()->addMenu(tr("帮助(&H)"));

    auto *toolbar = addToolBar(tr("对局"));
    toolbar->setMovable(false);
    toolbar->setToolButtonStyle(Qt::ToolButtonTextOnly);

    auto makeAction = [this](const QString &text, const QKeySequence &shortcut, const QString &tip,
                             auto slot) {
        auto *a = new QAction(text, this);
        if (!shortcut.isEmpty())
            a->setShortcut(shortcut);
        a->setToolTip(tip);
        a->setStatusTip(tip);
        connect(a, &QAction::triggered, this, slot);
        return a;
    };

    QAction *newAct = makeAction(tr("新对局"), QKeySequence::New,
                                 tr("新对局（Ctrl+N）：重新选择规则、引擎、执子"),
                                 [this] { startNewGame(); });
    undoAction_ = makeAction(tr("悔棋"), QKeySequence::Undo,
                             tr("悔棋（Ctrl+Z）：撤销到你上一手之前重新下"),
                             [this] { undoMove(); });
    QAction *swapAct = makeAction(tr("交换执子"), QKeySequence(Qt::CTRL | Qt::Key_T),
                                  tr("交换执子（Ctrl+T）：保留规则和引擎，黑白互换重开"),
                                  [this] { swapSides(); });
    QAction *restartAct = makeAction(tr("重新开始"), QKeySequence(Qt::CTRL | Qt::Key_R),
                                     tr("重新开始（Ctrl+R）：同样设置下再来一局"),
                                     [this] { restartCurrent(); });
    saveAction_ = makeAction(tr("保存棋谱…"), QKeySequence::Save,
                             tr("保存棋谱（Ctrl+S）：把当前对局导出为文本棋谱"),
                             [this] { saveRecord(); });
    resignAction_ = makeAction(tr("认输"), QKeySequence(Qt::CTRL | Qt::Key_L),
                               tr("认输（Ctrl+L）"), [this] { resignGame(); });

    gameMenu->addAction(newAct);
    gameMenu->addAction(undoAction_);
    gameMenu->addAction(swapAct);
    gameMenu->addAction(restartAct);
    gameMenu->addSeparator();
    gameMenu->addAction(saveAction_);
    gameMenu->addAction(resignAction_);
    gameMenu->addSeparator();
    auto *quitAct = new QAction(tr("退出"), this);
    quitAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q));
    connect(quitAct, &QAction::triggered, this, &QWidget::close);
    gameMenu->addAction(quitAct);

    coordsAction_ = viewMenu->addAction(tr("显示坐标"));
    coordsAction_->setCheckable(true);
    coordsAction_->setChecked(setup_.showCoordinates);
    coordsAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_K));
    coordsAction_->setToolTip(tr("显示 / 隐藏棋盘坐标（Ctrl+K）"));
    connect(coordsAction_, &QAction::toggled, this, &MainWindow::toggleCoordinates);

    helpMenu->addAction(tr("关于"), this, &MainWindow::showAbout);

    toolbar->addAction(newAct);
    toolbar->addAction(undoAction_);
    toolbar->addAction(swapAct);
    toolbar->addAction(restartAct);
    toolbar->addSeparator();
    toolbar->addAction(saveAction_);
    toolbar->addAction(resignAction_);

    hoverLabel_ = new QLabel(tr("坐标：—"), this);
    hoverLabel_->setMinimumWidth(96);
    hoverLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    statusBar()->addPermanentWidget(hoverLabel_);
    statusBar()->showMessage(tr("就绪"));

    thinkTimer_ = new QTimer(this);
    thinkTimer_->setInterval(200);
    connect(thinkTimer_, &QTimer::timeout, this, &MainWindow::updateThinkingLabel);

    saveAction_->setEnabled(false);
    resignAction_->setEnabled(false);
}

void MainWindow::loadSetup()
{
    QSettings settings;
    GameSetup s;
    s.rule = static_cast<RuleSet>(settings.value(QStringLiteral("game/rule"),
                                                 static_cast<int>(RuleSet::Renju)).toInt());
    s.humanStone = static_cast<Stone>(settings.value(QStringLiteral("game/humanStone"),
                                                     static_cast<int>(Stone::Black)).toInt());
    s.engineExe = settings.value(QStringLiteral("engine/exe")).toString();
    s.timeoutMs = settings.value(QStringLiteral("game/timeoutMs"), 15000).toInt();
    s.showCoordinates = settings.value(QStringLiteral("ui/showCoordinates"), true).toBool();
    s.forbiddenLoses = settings.value(QStringLiteral("game/forbiddenLoses"), false).toBool();

    if (s.engineExe.isEmpty() || !QFileInfo::exists(s.engineExe)) {
        const QVector<EngineEntry> engines = EngineRegistry::scan(EngineRegistry::defaultEngineDir());
        if (!engines.isEmpty())
            s.engineExe = engines.front().exePath;
    }
    setup_ = s;
    boardWidget_->setHumanStone(s.humanStone);
    boardWidget_->setRuleSet(s.rule);
    boardWidget_->setShowCoordinates(s.showCoordinates);
    if (coordsAction_)
        coordsAction_->setChecked(s.showCoordinates);
}

void MainWindow::showSetupAndStart()
{
    startNewGame();
}

void MainWindow::startNewGame()
{
    SetupDialog dialog(this);
    dialog.setSetup(setup_);
    if (dialog.exec() != QDialog::Accepted)
        return;
    beginGame(dialog.setup());
}

void MainWindow::restartCurrent()
{
    if (setup_.engineExe.isEmpty()) {
        startNewGame();
        return;
    }
    beginGame(setup_);
}

void MainWindow::startGame(const GameSetup &setup)
{
    beginGame(setup);
}

bool MainWindow::playHumanMove(int x, int y)
{
    if (!isHumanTurn() || thinking_)
        return false;
    if (!board_.isEmpty(x, y))
        return false;

    if (setup_.rule == RuleSet::Renju && setup_.humanStone == Stone::Black) {
        Board probe = board_;
        probe.place(x, y, Stone::Black);
        QString reason;
        if (isForbiddenBlackMove(probe, x, y, &reason)) {
            if (!setup_.forbiddenLoses) {
                statusLabel_->setText(tr("禁手：不能下这里"));
                detailLabel_->setText(reason);
                highlightPoint_ = QPoint(x, y);
                boardWidget_->setHighlightPoint(highlightPoint_);
                QApplication::beep();
                QTimer::singleShot(1800, this, [this, x, y] {
                    if (highlightPoint_ == QPoint(x, y)) {
                        highlightPoint_ = QPoint(-1, -1);
                        boardWidget_->setHighlightPoint(highlightPoint_);
                    }
                    if (isHumanTurn() && !thinking_ && !gameOver_)
                        updateStatusUi();
                });
                return false;
            }
        }
    }

    boardWidget_->setInteractive(false);
    if (!placeMove(x, y, setup_.humanStone))
        return false;
    if (gameOver_)
        return true;
    askEngineMove();
    return true;
}

void MainWindow::swapSides()
{
    if (setup_.engineExe.isEmpty()) {
        startNewGame();
        return;
    }
    GameSetup s = setup_;
    s.humanStone = (s.humanStone == Stone::Black) ? Stone::White : Stone::Black;
    beginGame(s);
}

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

    boardWidget_->setBoard(&board_);
    boardWidget_->setHumanStone(setup_.humanStone);
    boardWidget_->setRuleSet(setup_.rule);
    boardWidget_->setShowCoordinates(setup_.showCoordinates);
    boardWidget_->resetTransientState();
    boardWidget_->setInteractive(false);
    highlightPoint_ = QPoint(-1, -1);
    lastEngineMs_ = -1;
    againButton_->setVisible(false);
    saveAction_->setEnabled(false);
    resignAction_->setEnabled(false);
    updateWindowTitle();

    engine_->setOptions(engineOptions());
    engineLabel_->setText(tr("引擎：%1").arg(EngineRegistry::displayNameFor(setup_.engineExe)));

    updateMoveList();
    updateStatusUi();
    statusBar()->showMessage(tr("%1 · %2 · 每手 %3 毫秒")
                                 .arg(setup_.rule == RuleSet::Renju ? tr("连珠（有禁手）")
                                                                    : tr("自由规则（无禁手）"),
                                      setup_.humanStone == Stone::Black ? tr("你执黑先行")
                                                                        : tr("你执白后行"))
                                 .arg(setup_.timeoutMs));

    if (engineIsBlack()) {
        setThinking(true);
        engineSynced_ = true;
        if (!engine_->startNewGame()) {
            handleEngineFault(tr("引擎启动失败"));
            return;
        }
    } else {
        boardWidget_->setInteractive(true);
        updateStatusUi();
    }
    refreshForbiddenHints();
}

EngineOptions MainWindow::engineOptions() const
{
    EngineOptions opt;
    opt.exePath = setup_.engineExe;
    opt.rule = setup_.rule;
    opt.engineIsBlack = engineIsBlack();
    opt.timeoutTurnMs = setup_.timeoutMs;
    opt.boardSize = board_.size();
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
    playHumanMove(x, y);
}

bool MainWindow::placeMove(int x, int y, Stone stone)
{
    if (!board_.place(x, y, stone))
        return false;

    const MoveResult result = judgeMove(board_, x, y, setup_.rule);
    updateMoveList();
    refreshForbiddenHints();
    updateWindowTitle();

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
    return true;
}

void MainWindow::askEngineMove()
{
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
            board_.place(x, y, Stone::Black);
            updateMoveList();
            finishGame(Stone::White, tr("引擎走禁手（%1），判黑负").arg(reason), {});
            return;
        }
    }

    engineRetries_ = 0;
    lastEngineMs_ = elapsed;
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
                             tr("%1。请检查引擎文件，或换一个引擎再试。").arg(text));
        engineRetries_ = 0;
        boardWidget_->setInteractive(true);
        return;
    }
    if (!isHumanTurn())
        askEngineMove();
    else
        boardWidget_->setInteractive(true);
}

void MainWindow::undoMove()
{
    if (board_.moveCount() == 0)
        return;

    engine_->abort();
    engineSynced_ = false;
    setThinking(false);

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
    engine_->abort();
    engineSynced_ = false;
    boardWidget_->setInteractive(false);
    boardWidget_->setWinningLine(line);

    const bool humanWon = winner == setup_.humanStone;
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
    if (thinking) {
        boardWidget_->setInteractive(false);
        thinkElapsed_.start();
        thinkTimer_->start();
        updateThinkingLabel();
    } else {
        thinkTimer_->stop();
        updateStatusUi();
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
    detailLabel_->setText(detail);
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

void MainWindow::saveRecord()
{
    if (board_.moveCount() == 0)
        return;
    const QString defaultName =
        QStringLiteral("gomoku_%1.txt")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmm")));
    const QString path = QFileDialog::getSaveFileName(this, tr("保存棋谱"),
                                                      QDir::home().filePath(defaultName),
                                                      tr("文本棋谱 (*.txt)"));
    if (path.isEmpty())
        return;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("保存失败"), tr("无法写入文件：%1").arg(path));
        return;
    }
    file.write(recordText().toUtf8());
    file.close();
    statusBar()->showMessage(tr("棋谱已保存：%1").arg(QDir::toNativeSeparators(path)), 5000);
}

QString MainWindow::recordText() const
{
    QString out;
    out += tr("五子棋训练器 棋谱\n");
    out += tr("规则：%1\n").arg(setup_.rule == RuleSet::Renju ? tr("连珠（有禁手）")
                                                            : tr("自由规则（无禁手）"));
    out += tr("引擎：%1\n").arg(EngineRegistry::displayNameFor(setup_.engineExe));
    out += tr("执子：%1\n").arg(setup_.humanStone == Stone::Black ? tr("你执黑先行")
                                                                  : tr("你执白后行"));
    out += tr("手数：%1\n\n").arg(board_.moveCount());
    const auto &history = board_.history();
    for (size_t i = 0; i < history.size(); i += 2) {
        const Move &black = history[i];
        QString line = QStringLiteral("%1. %2").arg(static_cast<int>(i / 2) + 1, 3).arg(coordText(black.x, black.y), -4);
        if (i + 1 < history.size()) {
            const Move &white = history[i + 1];
            line += QStringLiteral("  ") + coordText(white.x, white.y);
        }
        out += line + QStringLiteral("\n");
    }
    return out;
}

void MainWindow::onHoverChanged(int x, int y)
{
    if (x < 0 || y < 0) {
        hoverLabel_->setText(tr("坐标：—"));
        return;
    }
    hoverLabel_->setText(tr("坐标：%1").arg(coordText(x, y)));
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

void MainWindow::toggleCoordinates(bool on)
{
    setup_.showCoordinates = on;
    boardWidget_->setShowCoordinates(on);
    QSettings settings;
    settings.setValue(QStringLiteral("ui/showCoordinates"), on);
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

void MainWindow::showAbout()
{
    QMessageBox::about(
        this, tr("关于五子棋训练器"),
        tr("<b>五子棋训练器 v%1</b><br><br>"
           "基于 Qt %2 的人机对弈训练工具，通过 Gomocup(pbrain) 协议驱动外部五子棋引擎。<br>"
           "支持自由规则与连珠禁手规则、自选引擎、自选执黑执白、悔棋复盘。<br><br>"
           "界面与棋盘绘制参考了 MIT 许可的 keyu-tian/Cpp-Gomoku-with-AI 项目。")
            .arg(QApplication::applicationVersion(), QString::fromLatin1(qVersion())));
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    engine_->abort();
    QMainWindow::closeEvent(event);
}
