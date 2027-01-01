#pragma once

#include <QMainWindow>
#include <QElapsedTimer>
#include <QPoint>
#include <QMap>
#include <QStringList>
#include <QVector>

#include <vector>

#include "core/board.h"
#include "core/engineclient.h"
#include "ui/setupdialog.h"
#include "ui/boardwidget.h"
#include "core/gamerecord.h"

class BoardWidget;
class QAction;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;
class QTimer;

namespace gomoku {

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    void showSetupAndStart();

    // 供脚本 / 自动化测试直接开一局（不弹设置框）
    void startGame(const GameSetup &setup);
    bool playHumanMove(int x, int y);
    bool createVariation(int x, int y);
    void undoLastMove() { undoMove(); }
    void resignNow() { resignGame(); }
    void restartNow() { restartCurrent(); }
    bool isGameOver() const { return gameOver_; }
    bool isThinking() const { return thinking_; }
    const Board &board() const { return board_; }
    BoardWidget *boardWidget() const { return boardWidget_; }

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void startNewGame();
    void restartCurrent();
    void swapSides();
    void undoMove();
    void resignGame();
    void saveRecord();
    void onPointClicked(int x, int y);
    void onEngineMove(int x, int y);
    void onEngineInfo(const QString &text);
    void onEngineFailed(const QString &message);
    void onEngineTimeout();
    void onHoverChanged(int x, int y);
    void onMoveRowClicked(int row, int column);
    void toggleCoordinates(bool on);
    void updateThinkingLabel();
    void showAbout();
    void analyzePosition();
    void onAnalysisCandidate(int rank, int eval, int depth, const QString &pv);
    void onAnalysisDone();
    void onAnalysisInfo(const QString &text);
    void showStats();
    void openRecord();
    void reviewPrev();
    void reviewNext();
    void reviewFirst();
    void reviewLast();
    void resumeFromReview();
    void toggleRowBottom(bool on);
    void toggleTheme(bool on);
    void toggleSound(bool on);
    void toggleProtocolLog(bool on);
    void setLanguage(const QString &code);
    void onHumanTimerTick();
    void openMatch();
    void openVariation();
    void askSwap2Choice();
    void askRifColorChoice();
    bool placeRifProposal(int x, int y);
    void chooseRifProposal(int index);
    void checkRifStage();
    void askSoosorvFirstSwap();
    void proceedSoosorvAfterFirstSwap();
    void askSoosorvSecondSwap();
    void checkSoosorvStage();
    void startSoosorvProposals();
    bool placeSoosorvProposal(int x, int y);
    void finishSoosorvProposals();

private:
    void buildUi();
    void loadSetup();
    void beginGame(const GameSetup &setup);
    bool placeMove(int x, int y, Stone stone);
    void askEngineMove();
    void refreshForbiddenHints();
    void updateStatusUi();
    void updateMoveList();
    void setThinking(bool thinking);
    void finishGame(Stone winner, const QString &text, const std::vector<QPoint> &line);
    void logEngine(const QString &text);
    void handleEngineFault(const QString &text);
    void updateWindowTitle();
    QString recordText() const;
    void setReviewPly(int ply);
    void updateReviewUi();
    void startHumanClock();
    void stopHumanClock();
    void recordStat(bool humanWon);
    bool placeSwap2AddedStone(int x, int y);
    void finishRifOpening();
    QVector<QPoint> suggestRifProposals();

    Stone sideToMove() const;
    bool isHumanTurn() const;
    bool engineIsBlack() const { return setup_.humanStone == Stone::White; }
    EngineOptions engineOptions() const;

    Board board_;
    GameSetup setup_;
    EngineClient *engine_ = nullptr;
    EngineClient *analysisEngine_ = nullptr;

    bool engineSynced_ = false;
    bool gameOver_ = false;
    bool thinking_ = false;
    int engineRetries_ = 0;

    BoardWidget *boardWidget_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    QLabel *detailLabel_ = nullptr;
    QTableWidget *moveTable_ = nullptr;
    QPlainTextEdit *engineLog_ = nullptr;
    QLabel *engineLabel_ = nullptr;
    QLabel *analysisLabel_ = nullptr;
    QTableWidget *analysisTable_ = nullptr;
    QLabel *hoverLabel_ = nullptr;
    QPushButton *againButton_ = nullptr;
    QTimer *thinkTimer_ = nullptr;
    QElapsedTimer thinkElapsed_;
    QAction *saveAction_ = nullptr;
    QAction *undoAction_ = nullptr;
    QAction *resignAction_ = nullptr;
    QAction *coordsAction_ = nullptr;
    QPoint highlightPoint_{-1, -1};
    qint64 lastEngineMs_ = -1;
    qint64 engineTimeSumMs_ = 0;
    int engineMoveCount_ = 0;
    int engineFouls_ = 0;
    // 分析
    QMap<int, QPair<int, QString>> analysisCandidates_;
    bool analysisActive_ = false;
    // 复盘
    bool reviewing_ = false;
    int reviewPly_ = 0;
    QVector<Move> reviewMoves_;
    QVector<QVector<Move>> branchHistory_;
    QVector<QVector<Move>> variations_;
    QVector<QVector<Move>> loadedVariations_;
    QVector<int> branchPly_;
    // 人类限时
    QTimer *humanTimer_ = nullptr;
    QElapsedTimer humanElapsed_;
    int humanLimitMs_ = 0;
    // 视图选项
    bool darkTheme_ = true;
    int boardStyle_ = 0;
    bool rowOneAtBottom_ = false;
    bool soundOn_ = true;
    bool protocolLog_ = false;
    bool swapRule_ = false;
    bool swapAsked_ = false;
    bool swap2_ = false;
    bool swap2Asked_ = false;
    bool swap2Adding_ = false;
    int swap2Added_ = 0;
    bool rifOpening_ = false;
    bool rifAsked_ = false;
    bool rifProposing_ = false;
    QVector<QPoint> rifProposals_;
    int rifWhiteChoice_ = -1;
    bool soosorv8_ = false;
    bool soosorvFirstAsked_ = false;
    bool soosorvSecondAsked_ = false;
    bool soosorvProposing_ = false;
    bool soosorvGenerating_ = false;
    bool soosorvDone_ = false;
    int soosorvN_ = 0;
    QVector<QPoint> soosorvProposals_;
    int soosorvOfferCount_ = 0;
    QVector<QPoint> soosorvOfferPoints_;
    QVector<Stone> soosorvOfferStones_;
    QAction *rowBottomAct_ = nullptr;
    QAction *themeAct_ = nullptr;
    QAction *soundAct_ = nullptr;
    QAction *protocolAct_ = nullptr;
    QAction *analysisAct_ = nullptr;
    QAction *stopAct_ = nullptr;
};

} // namespace gomoku
