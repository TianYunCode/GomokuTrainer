#pragma once

#include <QMainWindow>
#include <QElapsedTimer>
#include <QPoint>

#include <vector>

#include "core/board.h"
#include "core/engineclient.h"
#include "ui/setupdialog.h"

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

    Stone sideToMove() const;
    bool isHumanTurn() const;
    bool engineIsBlack() const { return setup_.humanStone == Stone::White; }
    EngineOptions engineOptions() const;

    Board board_;
    GameSetup setup_;
    EngineClient *engine_ = nullptr;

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
};

} // namespace gomoku
