#include "ui/mainwindow.h"

#include <QMap>
#include <QLabel>
#include <QStatusBar>
#include <QTableWidget>

#include "ui/boardwidget.h"

using namespace gomoku;

void MainWindow::analyzePosition()
{
    if (!EngineClient::supportsNbest(setup_.engineExe)) {
        statusBar()->showMessage(tr("当前引擎不支持多点分析，请选择 Rapfi 或 Yixin2018"), 5000);
        return;
    }
    if (reviewing_) {
        statusBar()->showMessage(tr("复盘模式下不能分析，请先“从当前手继续”"), 4000);
        return;
    }
    if (board_.moveCount() == 0) {
        statusBar()->showMessage(tr("棋盘还是空的，先下一手再分析"), 3000);
        return;
    }
    analysisActive_ = true;
    analysisCandidates_.clear();
    analysisTable_->setRowCount(0);
    boardWidget_->setCandidates({});
    analysisLabel_->setText(tr("分析中…"));
    EngineOptions opt = engineOptions();
    opt.engineIsBlack = false;
    opt.timeoutTurnMs = qMax(1000, setup_.timeoutMs);
    analysisEngine_->setOptions(opt);
    if (!analysisEngine_->startNewGame()) {
        analysisActive_ = false;
        analysisLabel_->setText(tr("分析引擎启动失败"));
        return;
    }
    analysisEngine_->sendAnalysisBoard(board_, sideToMove());
    analysisEngine_->requestMultiPV(4);
}

void MainWindow::onAnalysisCandidate(int rank, int eval, int depth, const QString &pv)
{
    Q_UNUSED(depth);
    if (!analysisActive_)
        return;
    if (rank == 1)
        analysisCandidates_.clear();
    analysisCandidates_.insert(rank, qMakePair(eval, pv));

    analysisTable_->setRowCount(analysisCandidates_.size());
    std::vector<BoardWidget::Candidate> marks;
    int row = 0;
    for (auto it = analysisCandidates_.cbegin(); it != analysisCandidates_.cend(); ++it, ++row) {
        const int r = it.key();
        const int score = it.value().first;
        const QString line = it.value().second;
        const QStringList tokens = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        const QString first = tokens.isEmpty() ? QString() : tokens.first();
        int x = -1;
        int y = -1;
        if (EngineClient::parseCoordToken(first, &x, &y))
            marks.push_back(BoardWidget::Candidate{x, y, r, score});
        analysisTable_->setItem(row, 0, new QTableWidgetItem(QString::number(r)));
        analysisTable_->setItem(row, 1,
                                new QTableWidgetItem((score > 0 ? QStringLiteral("+") : QString())
                                                     + QString::number(score)));
        analysisTable_->setItem(row, 2, new QTableWidgetItem(line));
    }
    boardWidget_->setCandidates(marks);
    if (analysisCandidates_.contains(1)) {
        const auto best = analysisCandidates_.value(1);
        const QString first = best.second.split(QLatin1Char(' '), Qt::SkipEmptyParts).value(0);
        analysisLabel_->setText(tr("建议：%1　评分 %2").arg(first).arg(best.first));
    }
}

void MainWindow::onAnalysisDone()
{
    if (!analysisActive_)
        return;
    analysisActive_ = false;
    analysisLabel_->setText(tr("分析完成（%1 个候选点）").arg(analysisCandidates_.size()));
}

void MainWindow::onAnalysisInfo(const QString &text)
{
    Q_UNUSED(text);
}

