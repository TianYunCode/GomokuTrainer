#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

class QThread;

namespace gomoku {

// 极简子进程封装：Win32 匿名管道 + CreateProcessW。
// 不使用 QProcess，因为 Qt 的命名管道 / 创建参数会触发部分加壳引擎
// （如 Yixin）的反调试保护导致拒绝运行。
class ChildProcess : public QObject {
    Q_OBJECT

public:
    explicit ChildProcess(QObject *parent = nullptr);
    ~ChildProcess() override;

    bool start(const QString &program, const QString &workingDirectory);
    bool isRunning() const;
    void write(const QByteArray &data);
    void kill();

signals:
    void dataReady(const QByteArray &data);
    void finished();

private:
    void closeHandles();

#ifdef Q_OS_WIN
    HANDLE hProcess_ = nullptr;
    HANDLE hStdinWrite_ = nullptr;
    HANDLE hStdoutRead_ = nullptr;
#endif
    QThread *reader_ = nullptr;
    bool running_ = false;
    bool killing_ = false;
};

} // namespace gomoku
