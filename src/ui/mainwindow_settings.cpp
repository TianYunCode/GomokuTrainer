#include "ui/mainwindow.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QMessageBox>
#include <QSettings>
#include <QStatusBar>
#include <QTableWidget>

#include "core/engineregistry.h"
#include "core/gamerecord.h"
#include "core/openings.h"

using namespace gomoku;

namespace {
QString coordText(int x, int y)
{
    return QStringLiteral("%1%2").arg(QChar('A' + x)).arg(y + 1);
}
} // namespace

void MainWindow::saveRecord()
{
    if (board_.moveCount() == 0)
        return;
    const QString defaultName =
        QStringLiteral("gomoku_%1.sgf")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmm")));
    const QString path = QFileDialog::getSaveFileName(this, tr("保存棋谱"),
                                                      QDir::home().filePath(defaultName),
                                                      tr("SGF 棋谱 (*.sgf);;JSON 棋谱 (*.json);;文本棋谱 (*.txt)"));
    if (path.isEmpty())
        return;
    GameRecord rec;
    rec.rule = setup_.rule;
    rec.engineName = EngineRegistry::displayNameFor(setup_.engineExe);
    rec.humanStone = setup_.humanStone;
    rec.date = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd"));
    const OpeningInfo oi = recognizeOpening(board_.history());
    if (oi.valid)
        rec.opening = oi.label();
    for (const Move &m : board_.history())
        rec.moves.push_back(m);
    for (const QVector<Move> &var : variations_) {
        std::vector<Move> line;
        for (const Move &m : var)
            line.push_back(m);
        rec.variations.push_back(line);
    }
    const QString lower = path.toLower();
    if (lower.endsWith(QStringLiteral(".sgf")) || lower.endsWith(QStringLiteral(".json"))) {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QMessageBox::warning(this, tr("保存失败"), tr("无法写入文件：%1").arg(path));
            return;
        }
        file.write((lower.endsWith(QStringLiteral(".sgf")) ? toSgfWithVariations(rec) : toJson(rec)).toUtf8());
        file.close();
        statusBar()->showMessage(tr("棋谱已保存：%1").arg(QDir::toNativeSeparators(path)), 5000);
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("保存失败"), tr("无法写入文件：%1").arg(path));
        return;
    }
    file.write(recordText().toUtf8());
    file.close();
    statusBar()->showMessage(tr("棋谱已保存：%1").arg(QDir::toNativeSeparators(path)), 5000);
}

QString MainWindow::recordText() const
{
    QString out;
    out += tr("五子棋训练器 棋谱\n");
    out += tr("规则：%1\n").arg(setup_.rule == RuleSet::Renju ? tr("连珠（有禁手）")
                                                            : tr("自由规则（无禁手）"));
    out += tr("引擎：%1\n").arg(EngineRegistry::displayNameFor(setup_.engineExe));
    out += tr("执子：%1\n").arg(setup_.humanStone == Stone::Black ? tr("你执黑先行")
                                                                  : tr("你执白后行"));
    out += tr("手数：%1\n\n").arg(board_.moveCount());
    const auto &history = board_.history();
    for (size_t i = 0; i < history.size(); i += 2) {
        const Move &black = history[i];
        QString line = QStringLiteral("%1. %2").arg(static_cast<int>(i / 2) + 1, 3).arg(coordText(black.x, black.y), -4);
        if (i + 1 < history.size()) {
            const Move &white = history[i + 1];
            line += QStringLiteral("  ") + coordText(white.x, white.y);
        }
        out += line + QStringLiteral("\n");
    }
    if (!variations_.isEmpty()) {
        out += tr("\n变招：\n");
        for (int v = 0; v < variations_.size(); ++v) {
            out += tr("变招 %1：").arg(v + 1);
            for (const Move &m : variations_.at(v)) {
                out += (m.stone == Stone::Black ? QStringLiteral(" B") : QStringLiteral(" W"));
                out += coordText(m.x, m.y);
            }
            out += QStringLiteral("\n");
        }
    }
    return out;
}

void MainWindow::showStats()
{
    QSettings st;
    QString text;
    const QVector<EngineEntry> engines = EngineRegistry::scan(EngineRegistry::defaultEngineDir());
    for (const EngineEntry &e : engines) {
        const QString key = QStringLiteral("stats/") + e.name;
        const int games = st.value(key + QStringLiteral("/games")).toInt();
        if (games <= 0)
            continue;
        const int wins = st.value(key + QStringLiteral("/wins")).toInt();
        const int losses = st.value(key + QStringLiteral("/losses")).toInt();
        const qint64 sumMs = st.value(key + QStringLiteral("/timeSumMs")).toLongLong();
        const int moves = st.value(key + QStringLiteral("/engineMoves")).toInt();
        const int fouls = st.value(key + QStringLiteral("/fouls")).toInt();
        text += tr("%1：%2 局，%3 胜 %4 负（胜率 %5%） · 引擎平均 %6 s · 禁手 %7 次\n")
                    .arg(e.name)
                    .arg(games)
                    .arg(wins)
                    .arg(losses)
                    .arg(games > 0 ? wins * 100 / games : 0)
                    .arg(moves > 0 ? QString::number(sumMs / 1000.0 / moves, 'f', 2) : QStringLiteral("—"))
                    .arg(fouls);
    }
    if (text.isEmpty())
        text = tr("还没有对局记录。");
    const QStringList hist = st.value(QStringLiteral("history/recent")).toStringList();
    if (!hist.isEmpty()) {
        text += tr("\n最近对局：\n");
        const int n = qMin(10, hist.size());
        for (int i = 0; i < n; ++i)
            text += hist.at(i) + QStringLiteral("\n");
    }
    QMessageBox::information(this, tr("对局统计"), text);
}

void MainWindow::recordStat(bool humanWon)
{
    if (setup_.engineExe.isEmpty())
        return;
    const QString key = QStringLiteral("stats/") + EngineRegistry::displayNameFor(setup_.engineExe);
    QSettings st;
    st.setValue(key + QStringLiteral("/games"), st.value(key + QStringLiteral("/games")).toInt() + 1);
    const QString suffix = humanWon ? QStringLiteral("/wins") : QStringLiteral("/losses");
    st.setValue(key + suffix, st.value(key + suffix).toInt() + 1);
    st.setValue(key + QStringLiteral("/timeSumMs"),
                st.value(key + QStringLiteral("/timeSumMs")).toLongLong() + engineTimeSumMs_);
    st.setValue(key + QStringLiteral("/engineMoves"),
                st.value(key + QStringLiteral("/engineMoves")).toInt() + engineMoveCount_);
    st.setValue(key + QStringLiteral("/fouls"),
                st.value(key + QStringLiteral("/fouls")).toInt() + engineFouls_);
}

void MainWindow::toggleCoordinates(bool on)
{
    setup_.showCoordinates = on;
    boardWidget_->setShowCoordinates(on);
    QSettings settings;
    settings.setValue(QStringLiteral("ui/showCoordinates"), on);
}

void MainWindow::toggleRowBottom(bool on)
{
    rowOneAtBottom_ = on;
    boardWidget_->setRowOneAtBottom(on);
    QSettings().setValue(QStringLiteral("ui/rowOneAtBottom"), on);
}

void MainWindow::toggleTheme(bool on)
{
    darkTheme_ = on;
    boardWidget_->setDarkTheme(on);
    QSettings().setValue(QStringLiteral("ui/darkTheme"), on);
}

void MainWindow::toggleSound(bool on)
{
    soundOn_ = on;
    QSettings().setValue(QStringLiteral("ui/sound"), on);
}

void MainWindow::toggleProtocolLog(bool on)
{
    protocolLog_ = on;
    QSettings().setValue(QStringLiteral("ui/protocolLog"), on);
}

void MainWindow::setLanguage(const QString &code)
{
    QSettings().setValue(QStringLiteral("ui/language"), code);
    QMessageBox::information(this, tr("语言 / Language"),
                             tr("语言设置已保存，重启程序后生效。"));
}

void MainWindow::showAbout()
{
    QMessageBox::about(
        this, tr("关于五子棋训练器"),
        tr("<b>五子棋训练器 v%1</b><br><br>"
           "基于 Qt %2 的人机对弈训练工具，通过 Gomocup(pbrain) 协议驱动外部五子棋引擎。<br>"
           "支持自由规则与连珠禁手规则、自选引擎、自选执黑执白、悔棋复盘。<br><br>"
           "界面与棋盘绘制参考了 MIT 许可的 keyu-tian/Cpp-Gomoku-with-AI 项目。")
            .arg(QApplication::applicationVersion(), QString::fromLatin1(qVersion())));
}

