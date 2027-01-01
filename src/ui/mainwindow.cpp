#include "ui/mainwindow.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QInputDialog>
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
#include "ui/matchdialog.h"
#include "core/openings.h"
#include "core/gamerecord.h"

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
    connect(engine_, &EngineClient::protocolSent, this, [this](const QString &line) {
        if (protocolLog_)
            logEngine(QStringLiteral("-> ") + line);
    });
    connect(engine_, &EngineClient::protocolReceived, this, [this](const QString &line) {
        if (protocolLog_)
            logEngine(QStringLiteral("<- ") + line);
    });

    analysisEngine_ = new EngineClient(this);
    connect(analysisEngine_, &EngineClient::candidateReady, this, &MainWindow::onAnalysisCandidate);
    connect(analysisEngine_, &EngineClient::moveReady, this, [this](int, int) { onAnalysisDone(); });
    connect(analysisEngine_, &EngineClient::info, this, &MainWindow::onAnalysisInfo);
    connect(analysisEngine_, &EngineClient::failed, this, [this](const QString &msg) {
        if (analysisActive_)
            logEngine(tr("[分析] %1").arg(msg));
    });
    connect(analysisEngine_, &EngineClient::timeout, this, [this] {
        if (analysisActive_) {
            analysisActive_ = false;
            analysisLabel_->setText(tr("分析超时"));
        }
    });

    humanTimer_ = new QTimer(this);
    humanTimer_->setInterval(500);
    connect(humanTimer_, &QTimer::timeout, this, &MainWindow::onHumanTimerTick);

    boardStyle_ = QSettings().value(QStringLiteral("ui/boardStyle"), 0).toInt();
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

    auto *analysisBox = new QGroupBox(tr("分析"), panel);
    auto *analysisLayout = new QVBoxLayout(analysisBox);
    analysisLabel_ = new QLabel(tr("F5 分析当前局面（需 Rapfi / Yixin）"), analysisBox);
    analysisLabel_->setWordWrap(true);
    analysisLabel_->setStyleSheet(QStringLiteral("color:#6b7280;"));
    analysisTable_ = new QTableWidget(0, 3, analysisBox);
    analysisTable_->setHorizontalHeaderLabels({tr("排名"), tr("评分"), tr("最佳变化")});
    analysisTable_->verticalHeader()->setVisible(false);
    analysisTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    analysisTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    analysisTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    analysisTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    analysisTable_->setSelectionMode(QAbstractItemView::NoSelection);
    analysisTable_->setShowGrid(false);
    analysisTable_->setFixedHeight(110);
    analysisLayout->addWidget(analysisLabel_);
    analysisLayout->addWidget(analysisTable_);
    panelLayout->addWidget(analysisBox);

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
    QAction *openAct = makeAction(tr("打开棋谱…"), QKeySequence::Open,
                                  tr("打开棋谱（Ctrl+O）：SGF 或 JSON"), [this] { openRecord(); });
    analysisAct_ = makeAction(tr("分析当前局面"), QKeySequence(Qt::Key_F5),
                              tr("F5：对当前局面做多点分析（Rapfi / Yixin）"),
                              [this] { analyzePosition(); });
    QAction *hintAct = makeAction(tr("提示最佳点"), QKeySequence(Qt::Key_F6),
                                  tr("F6：分析并提示最佳落点"), [this] { analyzePosition(); });
    QAction *matchAct = makeAction(tr("引擎对战…"), QKeySequence(Qt::CTRL | Qt::Key_M),
                                   tr("让两个引擎互相对战并统计结果"), [this] { openMatch(); });
    QAction *statsAct = makeAction(tr("对局统计…"), QKeySequence(Qt::CTRL | Qt::Key_I),
                                   tr("查看各引擎的战绩统计"), [this] { showStats(); });
    resignAction_ = makeAction(tr("认输"), QKeySequence(Qt::CTRL | Qt::Key_L),
                               tr("认输（Ctrl+L）"), [this] { resignGame(); });

    gameMenu->addAction(newAct);
    gameMenu->addAction(openAct);
    gameMenu->addAction(undoAction_);
    gameMenu->addAction(swapAct);
    gameMenu->addAction(restartAct);
    gameMenu->addSeparator();
    gameMenu->addAction(saveAction_);
    gameMenu->addAction(analysisAct_);
    stopAct_ = makeAction(tr("催促引擎（STOP）"), QKeySequence(),
                          tr("思考中立即让引擎给出当前最佳着法（发送 STOP）"), [this] {
                              if (thinking_) {
                                  engine_->requestStop();
                                  logEngine(tr("[提示] 已发送 STOP，等待引擎落子"));
                              }
                          });
    stopAct_->setEnabled(false);
    gameMenu->addAction(hintAct);
    gameMenu->addAction(stopAct_);
    gameMenu->addAction(matchAct);
    gameMenu->addAction(statsAct);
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

    rowBottomAct_ = viewMenu->addAction(tr("坐标从下往上（连珠习惯）"));
    rowBottomAct_->setCheckable(true);
    connect(rowBottomAct_, &QAction::toggled, this, &MainWindow::toggleRowBottom);

    themeAct_ = viewMenu->addAction(tr("深色主题"));
    themeAct_->setCheckable(true);
    connect(themeAct_, &QAction::toggled, this, &MainWindow::toggleTheme);

    auto *styleMenu = viewMenu->addMenu(tr("棋盘样式"));
    auto *styleGroup = new QActionGroup(this);
    styleGroup->setExclusive(true);
    const QStringList styleNames = {tr("经典木纹"), tr("素雅浅色"), tr("墨韵深色")};
    for (int i = 0; i < styleNames.size(); ++i) {
        QAction *a = styleMenu->addAction(styleNames.at(i));
        a->setCheckable(true);
        a->setChecked(i == boardStyle_);
        styleGroup->addAction(a);
        connect(a, &QAction::triggered, this, [this, i] {
            boardStyle_ = i;
            boardWidget_->setBoardStyle(i);
            QSettings().setValue(QStringLiteral("ui/boardStyle"), i);
        });
    }

    soundAct_ = viewMenu->addAction(tr("落子音效"));
    soundAct_->setCheckable(true);
    connect(soundAct_, &QAction::toggled, this, &MainWindow::toggleSound);

    protocolAct_ = viewMenu->addAction(tr("显示协议原文"));
    protocolAct_->setCheckable(true);
    connect(protocolAct_, &QAction::toggled, this, &MainWindow::toggleProtocolLog);

    auto *langMenu = viewMenu->addMenu(tr("语言 / Language"));
    QAction *zhAct = langMenu->addAction(QStringLiteral("中文"));
    connect(zhAct, &QAction::triggered, this, [this] { setLanguage(QStringLiteral("zh")); });
    QAction *enAct = langMenu->addAction(QStringLiteral("English"));
    connect(enAct, &QAction::triggered, this, [this] { setLanguage(QStringLiteral("en")); });

    auto *reviewMenu = gameMenu->addMenu(tr("复盘"));
    auto *prevAct = reviewMenu->addAction(tr("上一手"));
    prevAct->setShortcut(QKeySequence(Qt::Key_Left));
    connect(prevAct, &QAction::triggered, this, &MainWindow::reviewPrev);
    auto *nextAct = reviewMenu->addAction(tr("下一手"));
    nextAct->setShortcut(QKeySequence(Qt::Key_Right));
    connect(nextAct, &QAction::triggered, this, &MainWindow::reviewNext);
    auto *firstAct = reviewMenu->addAction(tr("开头"));
    firstAct->setShortcut(QKeySequence(Qt::Key_Home));
    connect(firstAct, &QAction::triggered, this, &MainWindow::reviewFirst);
    auto *lastAct = reviewMenu->addAction(tr("结尾"));
    lastAct->setShortcut(QKeySequence(Qt::Key_End));
    connect(lastAct, &QAction::triggered, this, &MainWindow::reviewLast);
    auto *resumeAct = reviewMenu->addAction(tr("从当前手继续"));
    resumeAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return));
    connect(resumeAct, &QAction::triggered, this, &MainWindow::resumeFromReview);
    auto *varAct = reviewMenu->addAction(tr("切换变招…"));
    varAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_B));
    connect(varAct, &QAction::triggered, this, &MainWindow::openVariation);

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
    s.openingIndex = settings.value(QStringLiteral("game/openingIndex"), -1).toInt();
    s.humanMoveLimitMs = settings.value(QStringLiteral("game/humanMoveLimitMs"), 0).toInt();
    s.analysisEnabled = settings.value(QStringLiteral("game/analysisEnabled"), false).toBool();
    s.swapRule = settings.value(QStringLiteral("game/swapRule"), false).toBool();
    s.hintCheck = settings.value(QStringLiteral("game/hintCheck"), true).toBool();
    s.engineThreads = settings.value(QStringLiteral("game/engineThreads"), 1).toInt();
    s.engineHashMb = settings.value(QStringLiteral("game/engineHashMb"), 256).toInt();
    s.ponder = settings.value(QStringLiteral("game/ponder"), false).toBool();
    darkTheme_ = settings.value(QStringLiteral("ui/darkTheme"), true).toBool();
    boardStyle_ = settings.value(QStringLiteral("ui/boardStyle"), 0).toInt();
    rowOneAtBottom_ = settings.value(QStringLiteral("ui/rowOneAtBottom"), false).toBool();
    soundOn_ = settings.value(QStringLiteral("ui/sound"), true).toBool();
    protocolLog_ = settings.value(QStringLiteral("ui/protocolLog"), false).toBool();

    if (s.engineExe.isEmpty() || !QFileInfo::exists(s.engineExe)) {
        const QVector<EngineEntry> engines = EngineRegistry::scan(EngineRegistry::defaultEngineDir());
        if (!engines.isEmpty())
            s.engineExe = engines.front().exePath;
    }
    setup_ = s;
    boardWidget_->setHumanStone(s.humanStone);
    boardWidget_->setRuleSet(s.rule);
    boardWidget_->setShowCoordinates(s.showCoordinates);
    boardWidget_->setDarkTheme(darkTheme_);
    boardWidget_->setBoardStyle(boardStyle_);
    boardWidget_->setRowOneAtBottom(rowOneAtBottom_);
    if (coordsAction_)
        coordsAction_->setChecked(s.showCoordinates);
    if (rowBottomAct_)
        rowBottomAct_->setChecked(rowOneAtBottom_);
    if (themeAct_)
        themeAct_->setChecked(darkTheme_);
    if (soundAct_)
        soundAct_->setChecked(soundOn_);
    if (protocolAct_)
        protocolAct_->setChecked(protocolLog_);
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
    if (swap2Adding_)
        return placeSwap2AddedStone(x, y);
    if (rifProposing_)
        return placeRifProposal(x, y);
    if (soosorvProposing_)
        return placeSoosorvProposal(x, y);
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

void MainWindow::setReviewPly(int ply)
{
    ply = qBound(0, ply, static_cast<int>(reviewMoves_.size()));
    reviewPly_ = ply;
    board_.reset();
    for (int i = 0; i < ply; ++i)
        board_.place(reviewMoves_[static_cast<size_t>(i)].x, reviewMoves_[static_cast<size_t>(i)].y,
                     reviewMoves_[static_cast<size_t>(i)].stone);
    updateMoveList();
    boardWidget_->setWinningLine({});
    boardWidget_->setInteractive(reviewing_);
    boardWidget_->setCandidates({});
    boardWidget_->setHighlightPoint(ply > 0 ? QPoint(reviewMoves_[static_cast<size_t>(ply - 1)].x,
                                                     reviewMoves_[static_cast<size_t>(ply - 1)].y)
                                            : QPoint(-1, -1));
    const OpeningInfo oi = recognizeOpening(board_.history());
    statusLabel_->setText(tr("复盘：第 %1 / %2 手").arg(ply).arg(reviewMoves_.size()));
    detailLabel_->setText(oi.valid ? tr("开局：%1").arg(oi.label()) : QString());
}

void MainWindow::updateReviewUi()
{
    stopHumanClock();
    saveAction_->setEnabled(!reviewMoves_.isEmpty());
    resignAction_->setEnabled(false);
    updateWindowTitle();
}

void MainWindow::reviewPrev()
{
    if (reviewing_)
        setReviewPly(reviewPly_ - 1);
}

void MainWindow::reviewNext()
{
    if (reviewing_)
        setReviewPly(reviewPly_ + 1);
}

void MainWindow::reviewFirst()
{
    if (reviewing_)
        setReviewPly(0);
}

void MainWindow::reviewLast()
{
    if (reviewing_)
        setReviewPly(static_cast<int>(reviewMoves_.size()));
}

void MainWindow::resumeFromReview()
{
    if (!reviewing_)
        return;
    reviewing_ = false;
    branchHistory_.clear();
    branchPly_.clear();
    reviewMoves_.clear();
    variations_.clear();
    gameOver_ = false;
    engineSynced_ = false;
    analysisEngine_->abort();
    boardWidget_->resetTransientState();
    updateMoveList();
    updateStatusUi();
    refreshForbiddenHints();
    if (isHumanTurn()) {
        boardWidget_->setInteractive(true);
        startHumanClock();
    } else {
        askEngineMove();
    }
}

void MainWindow::startHumanClock()
{
    stopHumanClock();
    if (humanLimitMs_ <= 0 || !isHumanTurn() || gameOver_)
        return;
    humanElapsed_.start();
    humanTimer_->start();
    onHumanTimerTick();
}

void MainWindow::stopHumanClock()
{
    if (humanTimer_)
        humanTimer_->stop();
}

void MainWindow::openMatch()
{
    MatchDialog dlg(this);
    dlg.exec();
}

void MainWindow::onHumanTimerTick()
{
    if (!isHumanTurn() || gameOver_) {
        humanTimer_->stop();
        return;
    }
    const qint64 left = humanLimitMs_ - humanElapsed_.elapsed();
    if (left <= 0) {
        humanTimer_->stop();
        finishGame(opponentOf(setup_.humanStone),
                   tr("你超时判负（每手 %1 秒）").arg(humanLimitMs_ / 1000), {});
        return;
    }
    updateStatusUi();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    engine_->abort();
    analysisEngine_->abort();
    humanTimer_->stop();
    QMainWindow::closeEvent(event);
}


void MainWindow::askRifColorChoice()
{
    if (gameOver_ || reviewing_ || !rifOpening_ || rifAsked_ || board_.moveCount() != 3)
        return;
    rifAsked_ = true;
    QMessageBox box(this);
    box.setWindowTitle(tr("五手两打：选择执子"));
    box.setText(tr("前三手已摆好。请选择你在本局执黑还是执白："));
    QPushButton *blackBtn = box.addButton(tr("我执黑"), QMessageBox::AcceptRole);
    QPushButton *whiteBtn = box.addButton(tr("我执白"), QMessageBox::ActionRole);
    box.addButton(QMessageBox::Cancel);
    box.exec();
    QPushButton *clicked = qobject_cast<QPushButton *>(box.clickedButton());
    setup_.humanStone = (clicked == whiteBtn) ? Stone::White : Stone::Black;
    boardWidget_->setHumanStone(setup_.humanStone);
    engine_->abort();
    engineSynced_ = false;
    updateWindowTitle();
    updateStatusUi();
    if (isHumanTurn()) {
        boardWidget_->setInteractive(true);
        startHumanClock();
    } else {
        askEngineMove();
    }
    QTimer::singleShot(0, this, [this] { checkRifStage(); });
}

QVector<QPoint> MainWindow::suggestRifProposals()
{
    QVector<QPoint> candidates;
    if (board_.moveCount() < 4)
        return candidates;
    const QPoint last = board_.lastPoint();
    const int n = board_.size();
    for (int dy = -2; dy <= 2 && candidates.size() < 6; ++dy) {
        for (int dx = -2; dx <= 2 && candidates.size() < 6; ++dx) {
            if (dx == 0 && dy == 0)
                continue;
            const int x = last.x() + dx;
            const int y = last.y() + dy;
            if (!board_.isEmpty(x, y))
                continue;
            Board probe = board_;
            probe.place(x, y, Stone::Black);
            if (judgeMove(probe, x, y, RuleSet::Renju).forbidden)
                continue;
            candidates.append(QPoint(x, y));
        }
    }
    return candidates;
}

void MainWindow::checkRifStage()
{
    if (!rifOpening_ || gameOver_ || reviewing_ || board_.moveCount() != 4)
        return;
    if (setup_.humanStone == Stone::Black) {
        rifProposing_ = true;
        stopHumanClock();
        boardWidget_->setInteractive(true);
        statusBar()->showMessage(tr("五手两打：请选择两个不同的第 5 手候选点（黑棋）"));
    } else {
        QTimer::singleShot(1000, this, [this] {
            if (!rifOpening_ || gameOver_ || reviewing_ || board_.moveCount() != 4)
                return;
            const QVector<QPoint> candidates = suggestRifProposals();
            if (candidates.size() < 2)
                return;
            rifProposals_.clear();
            rifProposals_.append(candidates.at(0));
            rifProposals_.append(candidates.at(1));
            chooseRifProposal(-1);
        });
    }
}

bool MainWindow::placeRifProposal(int x, int y)
{
    if (!rifProposing_ || !board_.isEmpty(x, y))
        return false;
    Board probe = board_;
    probe.place(x, y, Stone::Black);
    if (judgeMove(probe, x, y, RuleSet::Renju).forbidden) {
        statusBar()->showMessage(tr("禁手点，不能作为第 5 手候选"), 3000);
        return false;
    }
    if (!rifProposals_.isEmpty() && rifProposals_.contains(QPoint(x, y))) {
        statusBar()->showMessage(tr("候选点不能重复"), 3000);
        return false;
    }
    rifProposals_.append(QPoint(x, y));
    std::vector<BoardWidget::Candidate> marks;
    for (int i = 0; i < rifProposals_.size(); ++i) {
        const QPoint &pt = rifProposals_.at(i);
        marks.push_back(BoardWidget::Candidate{pt.x(), pt.y(), i + 1, 0});
    }
    boardWidget_->setCandidates(marks);
    statusBar()->showMessage(tr("五手两打：已选 %1 / 2 个候选点").arg(rifProposals_.size()));
    if (rifProposals_.size() < 2)
        return true;
    rifProposing_ = false;
    chooseRifProposal(-1);
    return true;
}

void MainWindow::chooseRifProposal(int index)
{
    if (rifProposals_.size() < 2)
        return;
    if (index < 0) {
        QMessageBox box(this);
        box.setWindowTitle(tr("五手两打：白方二选一"));
        box.setText(tr("黑方提出两个第 5 手候选，请选择保留哪一点："));
        QPushButton *first = box.addButton(tr("候选 1：%1").arg(coordText(rifProposals_.at(0).x(), rifProposals_.at(0).y())),
                                           QMessageBox::ActionRole);
        QPushButton *second = box.addButton(tr("候选 2：%1").arg(coordText(rifProposals_.at(1).x(), rifProposals_.at(1).y())),
                                            QMessageBox::ActionRole);
        box.addButton(QMessageBox::Cancel);
        box.exec();
        QPushButton *clicked = qobject_cast<QPushButton *>(box.clickedButton());
        index = (clicked == second) ? 1 : 0;
        if (clicked != first && clicked != second) {
            rifProposals_.clear();
            boardWidget_->setCandidates({});
            boardWidget_->setInteractive(true);
            return;
        }
    }
    const QPoint chosen = rifProposals_.at(index);
    const QPoint rejected = rifProposals_.at(1 - index);
    Q_UNUSED(rejected);
    rifWhiteChoice_ = index;
    rifProposals_.clear();
    boardWidget_->setCandidates({});
    if (!placeMove(chosen.x(), chosen.y(), Stone::Black)) {
        finishRifOpening();
        return;
    }
    if (gameOver_)
        return;
    finishRifOpening();
}

void MainWindow::finishRifOpening()
{
    rifProposing_ = false;
    boardWidget_->setInteractive(isHumanTurn());
    updateStatusUi();
    if (isHumanTurn())
        startHumanClock();
    else
        askEngineMove();
}


void MainWindow::askSoosorvFirstSwap()
{
    if (gameOver_ || reviewing_ || !soosorv8_ || soosorvFirstAsked_ || board_.moveCount() != 3)
        return;
    soosorvFirstAsked_ = true;
    QMessageBox box(this);
    box.setWindowTitle(tr("Soosorv-8：第一次换色"));
    box.setText(tr("前三手已摆好。是否交换执子？"));
    QPushButton *swapBtn = box.addButton(tr("换色"), QMessageBox::ActionRole);
    box.addButton(tr("不换色"), QMessageBox::AcceptRole);
    box.addButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() == swapBtn)
        setup_.humanStone = opponentOf(setup_.humanStone);
    boardWidget_->setHumanStone(setup_.humanStone);
    engine_->abort();
    engineSynced_ = false;
    updateWindowTitle();
    updateStatusUi();
    if (isHumanTurn()) {
        boardWidget_->setInteractive(true);
        startHumanClock();
    } else {
        askEngineMove();
    }
    QTimer::singleShot(0, this, [this] { checkSoosorvStage(); });
}

void MainWindow::askSoosorvSecondSwap()
{
    if (gameOver_ || reviewing_ || !soosorv8_ || soosorvSecondAsked_ || soosorvOfferCount_ != 1)
        return;
    soosorvSecondAsked_ = true;
    QMessageBox box(this);
    box.setWindowTitle(tr("Soosorv-8：第二次换色"));
    box.setText(tr("白方第 4 手已下。是否交换执子？"));
    QPushButton *swapBtn = box.addButton(tr("换色"), QMessageBox::ActionRole);
    box.addButton(tr("不换色"), QMessageBox::AcceptRole);
    box.addButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() == swapBtn)
        setup_.humanStone = opponentOf(setup_.humanStone);
    boardWidget_->setHumanStone(setup_.humanStone);
    engine_->abort();
    engineSynced_ = false;
    updateWindowTitle();
    updateStatusUi();
    QTimer::singleShot(0, this, [this] { checkSoosorvStage(); });
}

void MainWindow::rebuildSoosorvBoard()
{
    board_.reset();
    for (int i = 0; i < soosorvOfferCount_; ++i)
        board_.place(soosorvOfferPoints_.at(i).x(), soosorvOfferPoints_.at(i).y(), soosorvOfferStones_.at(i));
    updateMoveList();
    updateStatusUi();
    refreshForbiddenHints();
}

void MainWindow::checkSoosorvStage()
{
    if (!soosorv8_ || gameOver_ || reviewing_ || soosorvDone_)
        return;
    if (soosorvOfferCount_ == 0 && board_.moveCount() == 4) {
        const Move &w4 = board_.history().back();
        soosorvOfferPoints_.clear();
        soosorvOfferStones_.clear();
        for (const Move &m : board_.history()) {
            soosorvOfferPoints_.append(QPoint(m.x, m.y));
            soosorvOfferStones_.append(m.stone);
        }
        soosorvOfferCount_ = 4;
        Q_UNUSED(w4);
        askSoosorvSecondSwap();
        return;
    }
    if (soosorvOfferCount_ == 1 && soosorvN_ <= 0) {
        if (setup_.humanStone == Stone::White) {
            bool ok = false;
            const int n = QInputDialog::getInt(this, tr("Soosorv-8：声明候选数"),
                                               tr("请声明第 5 手候选数量（1–8）："), 2, 1, 8, 1, &ok);
            if (!ok)
                return;
            soosorvN_ = n;
        } else {
            soosorvN_ = 2;
        }
        QTimer::singleShot(300, this, [this] { checkSoosorvStage(); });
        return;
    }
    if (soosorvOfferCount_ >= 5 && soosorvProposals_.isEmpty()) {
        if (setup_.humanStone == Stone::Black) {
            soosorvProposing_ = true;
            stopHumanClock();
            boardWidget_->setInteractive(true);
            statusBar()->showMessage(tr("Soosorv-8：请点选 %1 个不同的第 5 手候选点").arg(soosorvN_));
        } else {
            soosorvGenerating_ = true;
            QTimer::singleShot(300, this, [this] { finishSoosorvProposals(); });
        }
    }
}

bool MainWindow::placeSoosorvProposal(int x, int y)
{
    if (!soosorvProposing_ || !board_.isEmpty(x, y))
        return false;
    Board probe = board_;
    probe.place(x, y, Stone::Black);
    if (judgeMove(probe, x, y, RuleSet::Renju).forbidden) {
        statusBar()->showMessage(tr("禁手点，不能作为第 5 手候选"), 3000);
        return false;
    }
    if (soosorvProposals_.contains(QPoint(x, y))) {
        statusBar()->showMessage(tr("候选点不能重复"), 3000);
        return false;
    }
    soosorvProposals_.append(QPoint(x, y));
    soosorvOfferPoints_.append(QPoint(x, y));
    soosorvOfferStones_.append(Stone::Black);
    soosorvOfferCount_++;
    rebuildSoosorvBoard();
    std::vector<BoardWidget::Candidate> marks;
    for (int i = 0; i < soosorvProposals_.size(); ++i) {
        const QPoint &pt = soosorvProposals_.at(i);
        marks.push_back(BoardWidget::Candidate{pt.x(), pt.y(), i + 1, 0});
    }
    boardWidget_->setCandidates(marks);
    statusBar()->showMessage(tr("Soosorv-8：已选 %1 / %2 个候选点")
                                 .arg(soosorvProposals_.size()).arg(soosorvN_));
    if (soosorvProposals_.size() >= soosorvN_) {
        soosorvProposing_ = false;
        finishSoosorvProposals();
    }
    return true;
}

void MainWindow::finishSoosorvProposals()
{
    soosorvGenerating_ = false;
    if (soosorvProposals_.isEmpty()) {
        QVector<QPoint> candidates = suggestRifProposals();
        for (int dx = -3; dx <= 3 && candidates.size() < soosorvN_; ++dx) {
            for (int dy = -3; dy <= 3 && candidates.size() < soosorvN_; ++dy) {
                const int x = 7 + dx;
                const int y = 7 + dy;
                if (!board_.isEmpty(x, y) || candidates.contains(QPoint(x, y)))
                    continue;
                Board probe = board_;
                probe.place(x, y, Stone::Black);
                if (!judgeMove(probe, x, y, RuleSet::Renju).forbidden)
                    candidates.append(QPoint(x, y));
            }
        }
        for (int i = 0; i < candidates.size() && i < soosorvN_; ++i) {
            soosorvProposals_.append(candidates.at(i));
            soosorvOfferPoints_.append(candidates.at(i));
            soosorvOfferStones_.append(Stone::Black);
            soosorvOfferCount_++;
        }
        rebuildSoosorvBoard();
    }
    if (soosorvProposals_.isEmpty())
        return;
    QMessageBox box(this);
    box.setWindowTitle(tr("Soosorv-8：白方选择第 5 手"));
    box.setText(tr("请选择保留哪一个黑方第 5 手候选："));
    std::vector<BoardWidget::Candidate> marks;
    for (int i = 0; i < soosorvProposals_.size(); ++i) {
        const QPoint &pt = soosorvProposals_.at(i);
        marks.push_back(BoardWidget::Candidate{pt.x(), pt.y(), i + 1, 0});
        box.addButton(tr("候选 %1：%2").arg(i + 1).arg(coordText(pt.x(), pt.y())),
                      QMessageBox::ActionRole);
    }
    box.addButton(QMessageBox::Cancel);
    boardWidget_->setCandidates(marks);
    box.exec();
    QPushButton *clicked = qobject_cast<QPushButton *>(box.clickedButton());
    int chosen = -1;
    for (int i = 0; i < soosorvProposals_.size(); ++i) {
        const QPoint &pt = soosorvProposals_.at(i);
        if (clicked && clicked->text().contains(coordText(pt.x(), pt.y()))) {
            chosen = i;
            break;
        }
    }
    boardWidget_->setCandidates({});
    if (chosen < 0) {
        soosorvProposals_.clear();
        boardWidget_->setInteractive(true);
        return;
    }
    soosorvOfferPoints_.resize(5);
    soosorvOfferStones_.resize(5);
    soosorvOfferCount_ = 5;
    soosorvOfferPoints_.append(soosorvProposals_.at(chosen));
    soosorvOfferStones_.append(Stone::Black);
    soosorvOfferCount_ = 6;
    soosorvProposals_.clear();
    soosorvDone_ = true;
    rebuildSoosorvBoard();
    boardWidget_->setInteractive(isHumanTurn());
    if (isHumanTurn())
        startHumanClock();
    else
        askEngineMove();
}



void MainWindow::openVariation()
{
    if (!reviewing_ || loadedVariations_.isEmpty())
        return;
    QMessageBox box(this);
    box.setWindowTitle(tr("选择变招"));
    box.setText(tr("请选择要查看的变招（主变化为第 0 项）："));
    QVector<QPushButton *> buttons;
    for (int i = 0; i < loadedVariations_.size(); ++i) {
        QPushButton *btn = box.addButton(tr("变招 %1（%2 手）").arg(i + 1).arg(loadedVariations_.at(i).size()),
                                         QMessageBox::ActionRole);
        buttons.append(btn);
    }
    QPushButton *mainBtn = box.addButton(tr("主变化"), QMessageBox::AcceptRole);
    box.addButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() == mainBtn) {
        reviewMoves_.clear();
        for (const QVector<Move> &var : loadedVariations_) {
            if (!var.isEmpty())
                reviewMoves_.push_back(var.first());
        }
        setReviewPly(static_cast<int>(reviewMoves_.size()));
        statusBar()->showMessage(tr("已切换到主变化"), 3000);
        return;
    }
    for (int i = 0; i < buttons.size(); ++i) {
        if (box.clickedButton() == buttons.at(i)) {
            reviewMoves_ = loadedVariations_.at(i);
            setReviewPly(static_cast<int>(reviewMoves_.size()));
            statusBar()->showMessage(tr("已切换到变招 %1").arg(i + 1), 3000);
            return;
        }
    }
}

