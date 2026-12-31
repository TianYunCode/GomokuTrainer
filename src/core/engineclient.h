#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTimer>

#include "core/board.h"
#include "core/childprocess.h"

namespace gomoku {

struct EngineOptions {
    QString exePath;
    RuleSet rule = RuleSet::Renju;
    bool engineIsBlack = false;
    int timeoutTurnMs = 15000;
    int boardSize = 15;
};

// 通过 stdin/stdout 驱动 Gomocup(pbrain) 协议引擎。
// 每次对局 / 悔棋后重新摆局面时都会重启进程，保证引擎内部状态与界面一致。
class EngineClient : public QObject {
    Q_OBJECT

public:
    explicit EngineClient(QObject *parent = nullptr);
    ~EngineClient() override;

    void setOptions(const EngineOptions &options);
    const EngineOptions &options() const { return opt_; }

    bool isRunning() const;
    QString engineName() const;

    // 新开一局：启动进程 -> START / INFO -> 若引擎先手则 BEGIN
    bool startNewGame();

    // 用 BOARD 命令把当前局面喂给引擎（会重启进程），引擎立即开始思考
    bool syncPosition(const Board &board);

    // 对手（人类）落子后调用
    void playOpponentMove(int x, int y);

    // 引擎先手时请求第一手
    void requestFirstMove();

    void abort();

signals:
    void started();
    void thinking();
    void moveReady(int x, int y);
    void info(const QString &text);
    void failed(const QString &message);
    void timeout();

private slots:
    void onDataReady(const QByteArray &data);
    void onProcessFinished();

private:
    void send(const QString &command);
    void handleLine(const QString &line);
    void armWatchdog(bool enabled);
    void killProcess();

    ChildProcess *proc_ = nullptr;
    EngineOptions opt_;
    QByteArray buffer_;
    QTimer watchdog_;
    bool expectingMove_ = false;
    bool shuttingDown_ = false;
};

} // namespace gomoku
