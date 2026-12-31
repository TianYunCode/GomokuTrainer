#pragma once

#include <QSet>
#include <QWidget>

#include <vector>

#include "core/board.h"

class BoardWidget : public QWidget {
    Q_OBJECT

public:
    struct Candidate {
        int x = 0;
        int y = 0;
        int rank = 0;
        int score = 0;
    };

    explicit BoardWidget(QWidget *parent = nullptr);

    void setBoard(const gomoku::Board *board);
    void setHumanStone(gomoku::Stone stone);
    void setRuleSet(gomoku::RuleSet rule);
    void setInteractive(bool interactive);
    void setShowCoordinates(bool on);
    void setRowOneAtBottom(bool on);
    void setDarkTheme(bool on);
    void setBoardStyle(int style);
    void setForbiddenPoints(const QSet<int> &points);
    void setWinningLine(const std::vector<QPoint> &line);
    void setHighlightPoint(const QPoint &point);
    void setResultOverlay(const QString &text, bool positive);
    void setCandidates(const std::vector<Candidate> &candidates);
    void setCursorPoint(const QPoint &point);
    QPoint cursorPoint() const { return cursor_; }
    void resetTransientState();

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void pointClicked(int x, int y);
    void hoverChanged(int x, int y);
    void cursorMoved(int x, int y);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;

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
    bool rowOneAtBottom_ = false;
    bool darkTheme_ = true;
    int boardStyle_ = 0;
    bool hasFocusRing_ = false;
    QPoint hover_{-1, -1};
    QPoint highlight_{-1, -1};
    QPoint cursor_{7, 7};
    QSet<int> forbidden_;
    std::vector<QPoint> winLine_;
    std::vector<Candidate> candidates_;
    QString resultText_;
    bool resultPositive_ = true;
};

