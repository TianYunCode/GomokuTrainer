#include "ui/mainwindow.h"

#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QInputDialog>
#include <QMessageBox>
#include <QStatusBar>
#include <QTableWidget>
#include <QVector>

#include "core/gamerecord.h"
#include "core/openings.h"

using namespace gomoku;

void MainWindow::openRecord()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("打开棋谱"), QDir::homePath(),
        tr("棋谱 (*.sgf *.SGF *.json *.JSON);;所有文件 (*.*)"));
    if (path.isEmpty())
        return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("打开失败"), tr("无法读取文件：%1").arg(path));
        return;
    }
    const QString text = QString::fromUtf8(file.readAll());
    GameRecord rec;
    const bool ok = path.endsWith(QStringLiteral(".sgf"), Qt::CaseInsensitive)
                        ? fromSgfWithVariations(text, &rec)
                        : fromJson(text, &rec);
    if (!ok) {
        QMessageBox::warning(this, tr("打开失败"), tr("不是有效的 SGF / JSON 棋谱。"));
        return;
    }
    engine_->abort();
    analysisEngine_->abort();
    stopHumanClock();
    setup_.rule = rec.rule;
    boardWidget_->setRuleSet(rec.rule);
    reviewMoves_.clear();
    for (const Move &m : rec.moves)
        reviewMoves_.push_back(m);
    branchHistory_.clear();
    branchPly_.clear();
    loadedVariations_.clear();
    variations_.clear();
    for (const std::vector<Move> &var : rec.variations) {
        QVector<Move> qvar;
        for (const Move &m : var)
            qvar.append(m);
        loadedVariations_.append(qvar);
        variations_.append(qvar);
    }
    reviewing_ = true;
    gameOver_ = false;
    thinking_ = false;
    boardWidget_->resetTransientState();
    setReviewPly(static_cast<int>(reviewMoves_.size()));
    updateReviewUi();
    statusBar()->showMessage(tr("已载入棋谱：%1").arg(QDir::toNativeSeparators(path)), 5000);
}

