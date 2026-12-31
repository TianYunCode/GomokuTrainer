#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QStringList>

#include "core/board.h"
#include "core/childprocess.h"

namespace gomoku {

struct EngineOptions {
    QString exePath;
    RuleSet rule = RuleSet::Renju;
    bool engineIsBlack = false;
    int timeoutTurnMs = 15000;
    int timeoutMatchMs = 1800000;
    int timeLeftMs = -1;
    int boardSize = 15;
    int threads = 1;      // Rapfi default_thread_num
    int hashMb = 256;     // INFO max_memory
    bool ponder = false;  // 后台思考（Rapfi）
};

enum class EngineKind {
    Generic,
    Rapfi,   // 支持 Yixin 扩展（YXNBEST / YXSHOWINFO / YXBOARD）
    Yixin,   // Yixin 扩展协议
    Slow,    // 不遵守 timeout_turn，需要放宽看门狗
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
    bool startNewGame(bool requestMove);

    // 用 BOARD 命令把当前局面喂给引擎（会重启进程），引擎立即开始思考
    bool syncPosition(const Board &board);

    // 对手（人类）落子后调用
    void playOpponentMove(int x, int y);

    // 引擎先手时请求第一手
    void requestFirstMove();

    // 把局面用 BOARD/DONE 发给引擎但不请求思考（分析/复盘模式），
    // 返回是否已完整发送并在等待 OK。
    void sendBoardOnly(const Board &board);

    // 分析用：Yixin 扩展 YXBOARD（不立即思考），随后调用 requestMultiPV。
    void sendAnalysisBoard(const Board &board, Stone selfColor);
    void requestMultiPV(int count);
    void requestBestline();

    // 发送 Yixin 扩展分析命令（仅 Rapfi / Yixin）。
    void sendRawCommand(const QString &command);

    // 尽量温和地停止思考：先 STOP，超时再 abort。
    void requestStop();

    // 读取并清除已探测到的能力信息。
    QString engineAbout() const { return about_; }
    QStringList capabilities() const { return capabilities_; }
    bool hasCapability(const QString &cap) const { return capabilities_.contains(cap); }
    static EngineKind kindFor(const QString &exePath);
    static bool supportsNbest(const QString &exePath);
    // 解析 Yixin 坐标（如 G6 -> x=6,y=5）
    static bool parseCoordToken(const QString &token, int *x, int *y);

    void abort();

signals:
    void started();
    void thinking();
    void moveReady(int x, int y);
    void info(const QString &text);
    void failed(const QString &message);
    void timeout();
    void protocolSent(const QString &line);
    void protocolReceived(const QString &line);
    void candidateReady(int rank, int eval, int depth, const QString &pv);
    void analysisFinished();
    void positionReady();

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
    QString about_;
    QStringList capabilities_;
};

} // namespace gomoku
