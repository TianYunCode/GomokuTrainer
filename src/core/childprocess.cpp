#include "core/childprocess.h"

#include <QDir>
#include <QFileInfo>
#include <QThread>
#include <QMetaObject>

#ifdef Q_OS_WIN
#include <vector>

namespace {

QString buildCommandLine(const QString &program)
{
    QString quoted = program;
    quoted.replace(QLatin1Char('"'), QStringLiteral("\""));
    return QLatin1Char('"') + quoted + QLatin1Char('"');
}

} // namespace
#endif

namespace gomoku {

ChildProcess::ChildProcess(QObject *parent)
    : QObject(parent)
{
}

ChildProcess::~ChildProcess()
{
    kill();
}

bool ChildProcess::isRunning() const
{
    return running_;
}

void ChildProcess::closeHandles()
{
#ifdef Q_OS_WIN
    if (hStdinWrite_) {
        CloseHandle(hStdinWrite_);
        hStdinWrite_ = nullptr;
    }
    if (hStdoutRead_) {
        CloseHandle(hStdoutRead_);
        hStdoutRead_ = nullptr;
    }
    if (hProcess_) {
        CloseHandle(hProcess_);
        hProcess_ = nullptr;
    }
#endif
}

bool ChildProcess::start(const QString &program, const QString &workingDirectory)
{
    kill();
    killing_ = false;

#ifdef Q_OS_WIN
    const QString nativeProgram = QDir::toNativeSeparators(program);
    if (!QFileInfo::exists(nativeProgram))
        return false;

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE stdinRead = nullptr;
    HANDLE stdinWrite = nullptr;
    HANDLE stdoutRead = nullptr;
    HANDLE stdoutWrite = nullptr;
    if (!CreatePipe(&stdinRead, &stdinWrite, &sa, 65536)) {
        return false;
    }
    if (!CreatePipe(&stdoutRead, &stdoutWrite, &sa, 65536)) {
        CloseHandle(stdinRead);
        CloseHandle(stdinWrite);
        return false;
    }
    // 父进程这一端不能被继承
    SetHandleInformation(stdinWrite, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(stdoutRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = stdinRead;
    si.hStdOutput = stdoutWrite;
    si.hStdError = stdoutWrite;

    std::vector<wchar_t> cmdLine;
    const QString cmd = buildCommandLine(nativeProgram);
    cmdLine.resize(static_cast<size_t>(cmd.size() + 1));
    cmd.toWCharArray(cmdLine.data());
    cmdLine[cmd.size()] = 0;

    const QString wd = workingDirectory.isEmpty() ? QFileInfo(nativeProgram).absolutePath()
                                                  : QDir::toNativeSeparators(workingDirectory);
    std::vector<wchar_t> wdLine(static_cast<size_t>(wd.size() + 1), 0);
    wd.toWCharArray(wdLine.data());

    PROCESS_INFORMATION pi{};
    const BOOL ok = CreateProcessW(nativeProgram.toStdWString().c_str(), cmdLine.data(), nullptr,
                                   nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                                   wdLine.data(), &si, &pi);
    CloseHandle(stdinRead);
    CloseHandle(stdoutWrite);
    if (!ok) {
        CloseHandle(stdinWrite);
        CloseHandle(stdoutRead);
        return false;
    }
    CloseHandle(pi.hThread);

    hProcess_ = pi.hProcess;
    hStdinWrite_ = stdinWrite;
    hStdoutRead_ = stdoutRead;
    running_ = true;

    reader_ = QThread::create([this] {
        std::vector<char> buffer(4096);
        for (;;) {
            DWORD got = 0;
            const BOOL okRead = ReadFile(hStdoutRead_, buffer.data(),
                                         static_cast<DWORD>(buffer.size()), &got, nullptr);
            if (!okRead || got == 0)
                break;
            emit dataReady(QByteArray(buffer.data(), static_cast<int>(got)));
        }
        if (!killing_)
            emit finished();
    });
    reader_->start();
    return true;
#else
    Q_UNUSED(program);
    Q_UNUSED(workingDirectory);
    return false;
#endif
}

void ChildProcess::write(const QByteArray &data)
{
#ifdef Q_OS_WIN
    if (!running_ || !hStdinWrite_)
        return;
    DWORD written = 0;
    WriteFile(hStdinWrite_, data.constData(), static_cast<DWORD>(data.size()), &written, nullptr);
#else
    Q_UNUSED(data);
#endif
}

void ChildProcess::kill()
{
    if (!running_ && !hProcess_) {
        if (reader_) {
            reader_->wait(2000);
            delete reader_;
            reader_ = nullptr;
        }
        return;
    }
    killing_ = true;
#ifdef Q_OS_WIN
    if (hStdinWrite_) {
        CloseHandle(hStdinWrite_);
        hStdinWrite_ = nullptr;
    }
    if (hProcess_) {
        TerminateProcess(hProcess_, 0);
        WaitForSingleObject(hProcess_, 1500);
    }
    if (reader_) {
        reader_->wait(2000);
        delete reader_;
        reader_ = nullptr;
    }
#endif
    closeHandles();
    running_ = false;
}

} // namespace gomoku
