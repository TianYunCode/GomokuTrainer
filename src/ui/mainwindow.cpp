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
        boardWidget_->setInteractive(false);
        QTimer::singleShot(0, this, [this] { askSoosorvFirstSwap(); });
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

void MainWindow::analyzePosition()
{
    if (!EngineClient::supportsNbest(setup_.engineExe)) {
        statusBar()->showMessage(tr("当前引擎不支持多点分析，请选择 Rapfi 或 Yixin2018"), 5000);
        return;
    }
    if (reviewing_) {
        statusBar()->showMessage(tr("复盘模式下不能分析，请先“从当前手继续”"), 4000);
        return;
    }
    if (board_.moveCount() == 0) {
        statusBar()->showMessage(tr("棋盘还是空的，先下一手再分析"), 3000);
        return;
    }
    analysisActive_ = true;
    analysisCandidates_.clear();
    analysisTable_->setRowCount(0);
    boardWidget_->setCandidates({});
    analysisLabel_->setText(tr("分析中…"));
    EngineOptions opt = engineOptions();
    opt.engineIsBlack = false;
    opt.timeoutTurnMs = qMax(1000, setup_.timeoutMs);
    analysisEngine_->setOptions(opt);
    if (!analysisEngine_->startNewGame()) {
        analysisActive_ = false;
        analysisLabel_->setText(tr("分析引擎启动失败"));
        return;
    }
    analysisEngine_->sendAnalysisBoard(board_, sideToMove());
    analysisEngine_->requestMultiPV(4);
}

void MainWindow::onAnalysisCandidate(int rank, int eval, int depth, const QString &pv)
{
    Q_UNUSED(depth);
    if (!analysisActive_)
        return;
    if (rank == 1)
        analysisCandidates_.clear();
    analysisCandidates_.insert(rank, qMakePair(eval, pv));

    analysisTable_->setRowCount(analysisCandidates_.size());
    std::vector<BoardWidget::Candidate> marks;
    int row = 0;
    for (auto it = analysisCandidates_.cbegin(); it != analysisCandidates_.cend(); ++it, ++row) {
        const int r = it.key();
        const int score = it.value().first;
        const QString line = it.value().second;
        const QStringList tokens = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        const QString first = tokens.isEmpty() ? QString() : tokens.first();
        int x = -1;
        int y = -1;
        if (EngineClient::parseCoordToken(first, &x, &y))
            marks.push_back(BoardWidget::Candidate{x, y, r, score});
        analysisTable_->setItem(row, 0, new QTableWidgetItem(QString::number(r)));
        analysisTable_->setItem(row, 1,
                                new QTableWidgetItem((score > 0 ? QStringLiteral("+") : QString())
                                                     + QString::number(score)));
        analysisTable_->setItem(row, 2, new QTableWidgetItem(line));
    }
    boardWidget_->setCandidates(marks);
    if (analysisCandidates_.contains(1)) {
        const auto best = analysisCandidates_.value(1);
        const QString first = best.second.split(QLatin1Char(' '), Qt::SkipEmptyParts).value(0);
        analysisLabel_->setText(tr("建议：%1　评分 %2").arg(first).arg(best.first));
    }
}

void MainWindow::onAnalysisDone()
{
    if (!analysisActive_)
        return;
    analysisActive_ = false;
    analysisLabel_->setText(tr("分析完成（%1 个候选点）").arg(analysisCandidates_.size()));
}

void MainWindow::onAnalysisInfo(const QString &text)
{
    Q_UNUSED(text);
}

void MainWindow::openRecord()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("打开棋谱"), QDir::homePath(),
        tr("棋谱 (*.sgf *.SGF *.json *.JSON);;所有文件 (*.*)"));
    if (path.isEmpty())
        return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("打开失败"), tr("无法读取文件：%1").arg(path));
        return;
    }
    const QString text = QString::fromUtf8(file.readAll());
    GameRecord rec;
    const bool ok = path.endsWith(QStringLiteral(".sgf"), Qt::CaseInsensitive)
                        ? fromSgfWithVariations(text, &rec)
                        : fromJson(text, &rec);
    if (!ok) {
        QMessageBox::warning(this, tr("打开失败"), tr("不是有效的 SGF / JSON 棋谱。"));
        return;
    }
    engine_->abort();
    analysisEngine_->abort();
    stopHumanClock();
    setup_.rule = rec.rule;
    boardWidget_->setRuleSet(rec.rule);
    reviewMoves_.clear();
    for (const Move &m : rec.moves)
        reviewMoves_.push_back(m);
    branchHistory_.clear();
    branchPly_.clear();
    loadedVariations_.clear();
    variations_.clear();
    for (const std::vector<Move> &var : rec.variations) {
        QVector<Move> qvar;
        for (const Move &m : var)
            qvar.append(m);
        loadedVariations_.append(qvar);
        variations_.append(qvar);
    }
    reviewing_ = true;
    gameOver_ = false;
    thinking_ = false;
    boardWidget_->resetTransientState();
    setReviewPly(static_cast<int>(reviewMoves_.size()));
    updateReviewUi();
    statusBar()->showMessage(tr("已载入棋谱：%1").arg(QDir::toNativeSeparators(path)), 5000);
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

