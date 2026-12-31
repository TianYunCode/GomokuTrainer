#include "core/engineclient.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

namespace gomoku {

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

    send(QStringLiteral("START %1").arg(opt_.boardSize));
    send(QStringLiteral("INFO timeout_turn %1").arg(opt_.timeoutTurnMs));
    send(QStringLiteral("INFO timeout_match 1800000"));
    send(QStringLiteral("INFO max_memory 268435456"));
    send(QStringLiteral("INFO game_type 1"));
    // bit0 = 必须正好五连, bit2 = 连珠规则
    send(QStringLiteral("INFO rule %1").arg(opt_.rule == RuleSet::Renju ? 5 : 0));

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
    proc_->write((command + QStringLiteral("\r\n")).toLatin1());
}

void EngineClient::armWatchdog(bool enabled)
{
    expectingMove_ = enabled;
    if (!enabled) {
        watchdog_.stop();
        return;
    }
    const int budget = qMax(8000, opt_.timeoutTurnMs + 8000);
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

void EngineClient::handleLine(const QString &line)
{
    static const QRegularExpression coordRe(QStringLiteral("^(\\d{1,2})\\s*,\\s*(\\d{1,2})$"));

    if (line.startsWith(QStringLiteral("MESSAGE "), Qt::CaseInsensitive)) {
        emit info(line.mid(8).trimmed());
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
    if (line.compare(QStringLiteral("OK"), Qt::CaseInsensitive) == 0)
        return;

    const QRegularExpressionMatch m = coordRe.match(line);
    if (m.hasMatch()) {
        const int x = m.captured(1).toInt();
        const int y = m.captured(2).toInt();
        armWatchdog(false);
        emit moveReady(x, y);
        return;
    }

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
