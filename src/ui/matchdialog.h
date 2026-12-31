#pragma once

#include <QDialog>
#include <QVector>

#include "core/board.h"
#include "core/engineclient.h"
#include "core/engineregistry.h"

class QComboBox;
class QCheckBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTimer;

namespace gomoku {

class MatchDialog : public QDialog {
    Q_OBJECT

public:
    explicit MatchDialog(QWidget *parent = nullptr);
    ~MatchDialog() override;
    void startProgrammatic(const QString &exeA, const QString &exeB, int games, int timeoutMs, RuleSet rule);

signals:
    void matchFinished();

private slots:
    void startMatch();
    void stopMatch();
    void onBlackMove(int x, int y);
    void onWhiteMove(int x, int y);
    void onBlackTimeout();
    void onWhiteTimeout();

private:
    struct MatchGame {
        QString blackExe, whiteExe, blackName, whiteName, nameA, nameB;
        bool aIsBlack = true;
    };

    void startGame();
    void finishGame(Stone winner, const QString &reason);
    void appendResult(const QString &black, const QString &white, const QString &winner,
                      const QString &reason, int plies, qint64 ms);

    QComboBox *engineA_ = nullptr;
    QComboBox *engineB_ = nullptr;
    QComboBox *ruleBox_ = nullptr;
    QCheckBox *roundRobinBox_ = nullptr;
    QSpinBox *gamesBox_ = nullptr;
    QSpinBox *timeoutBox_ = nullptr;
    QPushButton *startBtn_ = nullptr;
    QPushButton *stopBtn_ = nullptr;
    QLabel *progress_ = nullptr;
    QTableWidget *table_ = nullptr;

    EngineClient *black_ = nullptr;
    EngineClient *white_ = nullptr;
    Board board_;
    int totalGames_ = 0;
    int currentGame_ = 0;
    int aWins_ = 0;
    int bWins_ = 0;
    int draws_ = 0;
    bool running_ = false;
    bool expectingWhite_ = false;
    bool gameOver_ = false;
    QString exeA_;
    QString exeB_;
    QString nameA_;
    QString nameB_;
    RuleSet rule_ = RuleSet::Renju;
    int timeoutMs_ = 1000;
    qint64 gameStartMs_ = 0;
    QVector<MatchGame> schedule_;
};

} // namespace gomoku

