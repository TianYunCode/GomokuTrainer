#pragma once

#include <QSet>
#include <QWidget>

#include <vector>

#include "core/board.h"

class BoardWidget : public QWidget {
    Q_OBJECT

public:
    explicit BoardWidget(QWidget *parent = nullptr);

    void setBoard(const gomoku::Board *board);
    void setHumanStone(gomoku::Stone stone);
    void setRuleSet(gomoku::RuleSet rule);
    void setInteractive(bool interactive);
    void setShowCoordinates(bool on);
    void setForbiddenPoints(const QSet<int> &points);
    void setWinningLine(const std::vector<QPoint> &line);
    void setHighlightPoint(const QPoint &point);
    void setResultOverlay(const QString &text, bool positive);
    void resetTransientState();

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void pointClicked(int x, int y);
    void hoverChanged(int x, int y);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    QRectF boardArea() const;
    qreal gridStep() const;
    QPointF centerOf(int x, int y) const;
    QPoint cellAt(const QPoint &pos) const;

    const gomoku::Board *board_ = nullptr;
    gomoku::Stone humanStone_ = gomoku::Stone::Black;
    gomoku::RuleSet rule_ = gomoku::RuleSet::Renju;
    bool interactive_ = false;
    bool showCoords_ = true;
    QPoint hover_{-1, -1};
    QPoint highlight_{-1, -1};
    QSet<int> forbidden_;
    std::vector<QPoint> winLine_;
    QString resultText_;
    bool resultPositive_ = true;
};
