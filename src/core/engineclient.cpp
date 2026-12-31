#include "core/engineclient.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

namespace gomoku {

EngineKind EngineClient::kindFor(const QString &exePath)
{
    const QString lower = exePath.toLower();
    if (lower.contains(QStringLiteral("rapfi")))
        return EngineKind::Rapfi;
    if (lower.contains(QStringLiteral("yixin")))
        return EngineKind::Yixin;
    if (lower.contains(QStringLiteral("renjusolver")))
        return EngineKind::Slow;
    return EngineKind::Generic;
}

bool EngineClient::supportsNbest(const QString &exePath)
{
    const EngineKind k = kindFor(exePath);
    return k == EngineKind::Rapfi || k == EngineKind::Yixin;
}

EngineClient::EngineClient(QObject *parent)
    : QObject(parent)
{
    watchdog_.setSingleShot(true);
    connect(&watchdog_, &QTimer::timeout, this, [this] {
        if (!expectingMove_)
            return;
        expectingMove_ = false;
        emit timeout();
    });
}

EngineClient::~EngineClient()
{
    killProcess();
}

void EngineClient::setOptions(const EngineOptions &options)
{
    opt_ = options;
}

bool EngineClient::isRunning() const
{
    return proc_ && proc_->isRunning();
}

QString EngineClient::engineName() const
{
    if (opt_.exePath.isEmpty())
        return QString();
    return QFileInfo(opt_.exePath).completeBaseName();
}

void EngineClient::killProcess()
{
    if (!proc_)
        return;
    shuttingDown_ = true;
    proc_->kill();
    proc_->deleteLater();
    proc_ = nullptr;
    shuttingDown_ = false;
    expectingMove_ = false;
    watchdog_.stop();
    buffer_.clear();
}

void EngineClient::abort()
{
    killProcess();
}

bool EngineClient::startNewGame()
{
    killProcess();
    about_.clear();
    capabilities_.clear();

    if (opt_.exePath.isEmpty()) {
        emit failed(tr("没有选择引擎可执行文件"));
        return false;
    }
    const QFileInfo fi(opt_.exePath);
    if (!fi.exists()) {
        emit failed(tr("引擎不存在：%1").arg(opt_.exePath));
        return false;
    }

    proc_ = new ChildProcess(this);
    connect(proc_, &ChildProcess::dataReady, this, &EngineClient::onDataReady);
    connect(proc_, &ChildProcess::finished, this, &EngineClient::onProcessFinished);

    if (!proc_->start(fi.absoluteFilePath(), fi.absolutePath())) {
        const QString msg = tr("引擎启动失败：%1").arg(fi.absoluteFilePath());
        killProcess();
        emit failed(msg);
        return false;
    }

    send(QStringLiteral("ABOUT"));
    send(QStringLiteral("START %1").arg(opt_.boardSize));
    send(QStringLiteral("INFO timeout_turn %1").arg(opt_.timeoutTurnMs));
    send(QStringLiteral("INFO timeout_match %1").arg(opt_.timeoutMatchMs));
    send(QStringLiteral("INFO max_memory 268435456"));
    send(QStringLiteral("INFO game_type 1"));
    if (opt_.timeLeftMs >= 0)
        send(QStringLiteral("INFO time_left %1").arg(opt_.timeLeftMs));
    // Gomocup 的 rule=5 是 exact-five + renju；Rapfi 的扩展协议把
    // rule=4 解释为 Renju，把 rule=5 留给 Swap1，必须单独适配。
    int ruleCode = 0;
    if (opt_.rule == RuleSet::Renju)
        ruleCode = (kindFor(opt_.exePath) == EngineKind::Rapfi) ? 4 : 5;
    send(QStringLiteral("INFO rule %1").arg(ruleCode));

    const EngineKind kind = kindFor(opt_.exePath);
    if (kind == EngineKind::Rapfi || kind == EngineKind::Yixin)
        send(QStringLiteral("YXSHOWINFO"));

    emit started();

    if (opt_.engineIsBlack)
        requestFirstMove();
    return true;
}

bool EngineClient::syncPosition(const Board &board)
{
    killProcess();

    if (!startNewGame())
        return false;

    send(QStringLiteral("BOARD"));
    const Stone myColor = opt_.engineIsBlack ? Stone::Black : Stone::White;
    for (const Move &m : board.history())
        send(QString("%1,%2,%3").arg(m.x).arg(m.y).arg(m.stone == myColor ? 1 : 2));
    send(QStringLiteral("DONE"));

    armWatchdog(true);
    emit thinking();
    return true;
}

void EngineClient::sendBoardOnly(const Board &board)
{
    if (!isRunning())
        return;
    send(QStringLiteral("BOARD"));
    const Stone myColor = opt_.engineIsBlack ? Stone::Black : Stone::White;
    for (const Move &m : board.history())
        send(QString("%1,%2,%3").arg(m.x).arg(m.y).arg(m.stone == myColor ? 1 : 2));
    send(QStringLiteral("DONE"));
}

void EngineClient::sendAnalysisBoard(const Board &board, Stone selfColor)
{
    if (!isRunning())
        return;
    send(QStringLiteral("YXBOARD"));
    for (const Move &m : board.history())
        send(QString("%1,%2,%3").arg(m.x).arg(m.y).arg(m.stone == selfColor ? 1 : 2));
    send(QStringLiteral("DONE"));
}

void EngineClient::requestMultiPV(int count)
{
    if (!isRunning())
        return;
    send(QStringLiteral("YXNBEST %1").arg(qMax(1, count)));
    armWatchdog(true);
    emit thinking();
}

void EngineClient::requestBestline()
{
    if (!isRunning())
        return;
    send(QStringLiteral("BESTLINE"));
}

void EngineClient::sendRawCommand(const QString &command)
{
    if (!isRunning())
        return;
    send(command);
}

void EngineClient::requestStop()
{
    if (!isRunning())
        return;
    send(QStringLiteral("STOP"));
}

void EngineClient::requestFirstMove()
{
    if (!isRunning())
        return;
    send(QStringLiteral("BEGIN"));
    armWatchdog(true);
    emit thinking();
}

void EngineClient::playOpponentMove(int x, int y)
{
    if (!isRunning())
        return;
    send(QStringLiteral("TURN %1,%2").arg(x).arg(y));
    armWatchdog(true);
    emit thinking();
}

void EngineClient::send(const QString &command)
{
    if (!isRunning())
        return;
    emit protocolSent(command);
    proc_->write((command + QStringLiteral("\r\n")).toLatin1());
}

void EngineClient::armWatchdog(bool enabled)
{
    expectingMove_ = enabled;
    if (!enabled) {
        watchdog_.stop();
        return;
    }
    int budget = qMax(8000, opt_.timeoutTurnMs + 8000);
    if (kindFor(opt_.exePath) == EngineKind::Slow)
        budget = qMax(budget, 180000); // RenjuSolver 不遵守 timeout_turn
    watchdog_.start(budget);
}

void EngineClient::onDataReady(const QByteArray &data)
{
    if (!proc_)
        return;
    buffer_.append(data);

    int idx = -1;
    while ((idx = buffer_.indexOf('\n')) >= 0) {
        QByteArray raw = buffer_.left(idx);
        buffer_.remove(0, idx + 1);
        if (raw.endsWith('\r'))
            raw.chop(1);
        const QString line = QString::fromLatin1(raw).trimmed();
        if (!line.isEmpty())
            handleLine(line);
    }
}

bool EngineClient::parseCoordToken(const QString &token, int *x, int *y)
{
    if (token.size() < 2)
        return false;
    const QChar col = token.at(0).toUpper();
    if (col < QLatin1Char('A') || col > QLatin1Char('O'))
        return false;
    bool ok = false;
    const int row = token.mid(1).toInt(&ok);
    if (!ok)
        return false;
    *x = col.unicode() - 'A';
    *y = row - 1;
    return *x >= 0 && *x < 15 && *y >= 0 && *y < 15;
}

void EngineClient::handleLine(const QString &line)
{
    static const QRegularExpression coordRe(QStringLiteral("^(\\d{1,2})\\s*,\\s*(\\d{1,2})$"));
    static const QRegularExpression nbestRe(
        QStringLiteral("^\\((\\d+)\\)\\s+(-?\\d+)\\s*\\|\\s*[^|]+\\|\\s*(.+)$"));

    emit protocolReceived(line);

    if (line.startsWith(QStringLiteral("MESSAGE "), Qt::CaseInsensitive)) {
        const QString text = line.mid(8).trimmed();
        const QRegularExpressionMatch nb = nbestRe.match(text);
        if (nb.hasMatch()) {
            const int rank = nb.captured(1).toInt();
            const int eval = nb.captured(2).toInt();
            const QString pv = nb.captured(3).trimmed();
            emit candidateReady(rank, eval, 0, pv);
            return;
        }
        if (text.startsWith(QStringLiteral("INFO "))) {
            const QStringList parts = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);
            if (parts.size() >= 2)
                capabilities_.append(parts.at(1).toLower());
        } else if (about_.isEmpty()
                   && !text.contains(QStringLiteral("weight"), Qt::CaseInsensitive)
                   && !text.contains(QStringLiteral("config"), Qt::CaseInsensitive)) {
            if (text.contains(QStringLiteral("Rapfi"), Qt::CaseInsensitive)
                || text.contains(QStringLiteral("Yixin"), Qt::CaseInsensitive)
                || text.contains(QStringLiteral("name="), Qt::CaseInsensitive))
                about_ = text;
        }
        emit info(text);
        return;
    }
    if (line.startsWith(QStringLiteral("DEBUG "), Qt::CaseInsensitive)) {
        emit info(line.mid(6).trimmed());
        return;
    }
    if (line.startsWith(QStringLiteral("ERROR"), Qt::CaseInsensitive)) {
        emit info(line);
        emit failed(line);
        return;
    }
    if (line.startsWith(QStringLiteral("UNKNOWN"), Qt::CaseInsensitive)) {
        emit info(line);
        return;
    }
    if (line.compare(QStringLiteral("OK"), Qt::CaseInsensitive) == 0) {
        emit positionReady();
        return;
    }

    const QRegularExpressionMatch m = coordRe.match(line);
    if (m.hasMatch()) {
        const int x = m.captured(1).toInt();
        const int y = m.captured(2).toInt();
        armWatchdog(false);
        emit moveReady(x, y);
        return;
    }

    if (line.startsWith(QStringLiteral("name="), Qt::CaseInsensitive))
        about_ = line;

    emit info(line);
}

void EngineClient::onProcessFinished()
{
    if (shuttingDown_)
        return;
    if (expectingMove_)
        emit failed(tr("引擎进程已退出"));
}

} // namespace gomoku

