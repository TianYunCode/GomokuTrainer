#include "ui/boardwidget.h"

#include <QFocusEvent>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QRadialGradient>

#include <cmath>

using namespace gomoku;

namespace {
const int kStarPoints[5][2] = {{3, 3}, {11, 3}, {7, 7}, {3, 11}, {11, 11}};
}

BoardWidget::BoardWidget(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setMinimumSize(360, 360);
}

void BoardWidget::setBoard(const Board *board)
{
    board_ = board;
    update();
}

void BoardWidget::setHumanStone(Stone stone)
{
    humanStone_ = stone;
    update();
}

void BoardWidget::setRuleSet(RuleSet rule)
{
    rule_ = rule;
    update();
}

void BoardWidget::setInteractive(bool interactive)
{
    interactive_ = interactive;
    if (!interactive_)
        hover_ = QPoint(-1, -1);
    update();
}

void BoardWidget::setShowCoordinates(bool on)
{
    showCoords_ = on;
    update();
}

void BoardWidget::setRowOneAtBottom(bool on)
{
    rowOneAtBottom_ = on;
    update();
}

void BoardWidget::setDarkTheme(bool on)
{
    darkTheme_ = on;
    update();
}

void BoardWidget::setForbiddenPoints(const QSet<int> &points)
{
    forbidden_ = points;
    update();
}

void BoardWidget::setWinningLine(const std::vector<QPoint> &line)
{
    winLine_ = line;
    update();
}

void BoardWidget::setHighlightPoint(const QPoint &point)
{
    highlight_ = point;
    update();
}

void BoardWidget::setResultOverlay(const QString &text, bool positive)
{
    resultText_ = text;
    resultPositive_ = positive;
    update();
}

void BoardWidget::setBoardStyle(int style)
{
    boardStyle_ = style;
    update();
}

void BoardWidget::setCandidates(const std::vector<Candidate> &candidates)
{
    candidates_ = candidates;
    update();
}

void BoardWidget::setCursorPoint(const QPoint &point)
{
    cursor_ = point;
    update();
}

void BoardWidget::resetTransientState()
{
    hover_ = QPoint(-1, -1);
    highlight_ = QPoint(-1, -1);
    winLine_.clear();
    forbidden_.clear();
    resultText_.clear();
    candidates_.clear();
    update();
}

QSize BoardWidget::sizeHint() const
{
    return QSize(660, 660);
}

QSize BoardWidget::minimumSizeHint() const
{
    return QSize(380, 380);
}

QRectF BoardWidget::boardArea() const
{
    const qreal pad = showCoords_ ? 34.0 : 14.0;
    QRectF r = QRectF(rect()).adjusted(pad, pad, -pad, -pad);
    const qreal side = qMin(r.width(), r.height());
    if (side <= 0)
        return QRectF();
    return QRectF(r.center().x() - side / 2.0, r.center().y() - side / 2.0, side, side);
}

qreal BoardWidget::gridStep() const
{
    const int n = board_ ? board_->size() : 15;
    return boardArea().width() / static_cast<qreal>(n);
}

QPointF BoardWidget::centerOf(int x, int y) const
{
    const QRectF area = boardArea();
    const qreal step = gridStep();
    return QPointF(area.left() + step * (x + 0.5), area.top() + step * (y + 0.5));
}

QPoint BoardWidget::cellAt(const QPoint &pos) const
{
    if (!board_ || !boardArea().contains(pos))
        return QPoint(-1, -1);
    const QRectF area = boardArea();
    const qreal step = gridStep();
    const int x = static_cast<int>(std::floor((pos.x() - area.left()) / step));
    const int y = static_cast<int>(std::floor((pos.y() - area.top()) / step));
    if (!board_->inBounds(x, y))
        return QPoint(-1, -1);
    return QPoint(x, y);
}

void BoardWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    QLinearGradient bg(0, 0, 0, height());
    if (darkTheme_) {
        bg.setColorAt(0.0, QColor(0x24, 0x26, 0x2b));
        bg.setColorAt(1.0, QColor(0x17, 0x18, 0x1c));
    } else {
        bg.setColorAt(0.0, QColor(0xf6, 0xf3, 0xec));
        bg.setColorAt(1.0, QColor(0xe6, 0xe0, 0xd2));
    }
    p.fillRect(rect(), bg);

    if (!board_) {
        p.setPen(darkTheme_ ? QColor(0x88, 0x88, 0x88) : QColor(0x55, 0x55, 0x55));
        p.drawText(rect(), Qt::AlignCenter, tr("请开始新对局"));
        return;
    }

    const QRectF area = boardArea();
    const qreal step = gridStep();
    const int n = board_->size();

    // 棋盘底色（按样式：0=木纹 1=素雅浅色 2=墨韵深色）
    QColor cTop(0xf0, 0xdb, 0xac), cMid(0xe8, 0xcb, 0x92), cBot(0xdd, 0xbf, 0x83);
    QColor cGrid(0x6f, 0x55, 0x2f), cStar(0x5f, 0x46, 0x24);
    if (boardStyle_ == 1) {
        cTop = QColor(0xfb, 0xfa, 0xf6); cMid = QColor(0xf3, 0xf1, 0xea); cBot = QColor(0xe9, 0xe6, 0xdc);
        cGrid = QColor(0x3a, 0x3a, 0x3a); cStar = QColor(0x22, 0x22, 0x22);
    } else if (boardStyle_ == 2) {
        cTop = QColor(0x3c, 0x40, 0x47); cMid = QColor(0x2f, 0x32, 0x38); cBot = QColor(0x25, 0x27, 0x2c);
        cGrid = QColor(0xb8, 0xbe, 0xc8); cStar = QColor(0xc9, 0xce, 0xd6);
    }
    QLinearGradient wood(area.topLeft(), area.bottomRight());
    wood.setColorAt(0.0, cTop);
    wood.setColorAt(0.5, cMid);
    wood.setColorAt(1.0, cBot);
    p.setPen(Qt::NoPen);
    p.setBrush(wood);
    p.drawRoundedRect(area.adjusted(-step * 0.22, -step * 0.22, step * 0.22, step * 0.22),
                      step * 0.18, step * 0.18);

    // 网格
    QColor gridCol = cGrid;
    gridCol.setAlpha(210);
    QPen gridPen(gridCol);
    gridPen.setWidthF(qMax(1.0, step * 0.022));
    p.setPen(gridPen);
    for (int i = 0; i < n; ++i) {
        const qreal t = area.top() + step * (i + 0.5);
        p.drawLine(QPointF(area.left() + step * 0.5, t), QPointF(area.right() - step * 0.5, t));
        const qreal l = area.left() + step * (i + 0.5);
        p.drawLine(QPointF(l, area.top() + step * 0.5), QPointF(l, area.bottom() - step * 0.5));
    }
    QColor borderCol = cGrid;
    borderCol.setAlpha(235);
    QPen borderPen(borderCol);
    borderPen.setWidthF(qMax(1.4, step * 0.05));
    p.setPen(borderPen);
    p.setBrush(Qt::NoBrush);
    p.drawLine(QPointF(area.left() + step * 0.5, area.top() + step * 0.5),
               QPointF(area.left() + step * 0.5, area.bottom() - step * 0.5));
    p.drawLine(QPointF(area.right() - step * 0.5, area.top() + step * 0.5),
               QPointF(area.right() - step * 0.5, area.bottom() - step * 0.5));
    p.drawLine(QPointF(area.left() + step * 0.5, area.top() + step * 0.5),
               QPointF(area.right() - step * 0.5, area.top() + step * 0.5));
    p.drawLine(QPointF(area.left() + step * 0.5, area.bottom() - step * 0.5),
               QPointF(area.right() - step * 0.5, area.bottom() - step * 0.5));

    // 星位
    p.setPen(Qt::NoPen);
    p.setBrush(cStar);
    for (const auto &sp : kStarPoints) {
        if (sp[0] >= n || sp[1] >= n)
            continue;
        p.drawEllipse(centerOf(sp[0], sp[1]), step * 0.075, step * 0.075);
    }

    // 坐标
    if (showCoords_) {
        QFont f = font();
        f.setPointSizeF(qMax(7.0, qMin(11.0, step * 0.34)));
        p.setFont(f);
        p.setPen(darkTheme_ ? QColor(0xcf, 0xc6, 0xb4, 220) : QColor(0x4a, 0x45, 0x3c));
        for (int i = 0; i < n; ++i) {
            const QChar col('A' + i);
            const QRectF r(area.left() + step * i, area.top() - step * 0.72, step, step * 0.6);
            p.drawText(r, Qt::AlignCenter, QString(col));
            const int row = rowOneAtBottom_ ? (n - i) : (i + 1);
            const QRectF r2(area.left() - step * 0.80, area.top() + step * i, step * 0.62, step);
            p.drawText(r2, Qt::AlignCenter, QString::number(row));
        }
    }

    const qreal radius = step * 0.44;
    const QPoint last = board_->lastPoint();

    // 棋子
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const Stone s = board_->at(x, y);
            if (s == Stone::Empty)
                continue;
            const QPointF c = centerOf(x, y);

            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, 60));
            p.drawEllipse(c + QPointF(step * 0.03, step * 0.05), radius, radius);

            QRadialGradient g(c - QPointF(radius * 0.35, radius * 0.40), radius * 1.75);
            if (s == Stone::Black) {
                g.setColorAt(0.0, QColor(0x6a, 0x6a, 0x6a));
                g.setColorAt(0.45, QColor(0x26, 0x26, 0x26));
                g.setColorAt(1.0, QColor(0x05, 0x05, 0x05));
                p.setBrush(g);
            } else {
                g.setColorAt(0.0, QColor(0xff, 0xff, 0xff));
                g.setColorAt(0.62, QColor(0xf2, 0xf2, 0xf2));
                g.setColorAt(1.0, QColor(0xc2, 0xc2, 0xc2));
                p.setBrush(g);
            }
            p.drawEllipse(c, radius, radius);

            if (s == Stone::White) {
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(QColor(0x8f, 0x8f, 0x8f, 200), qMax(0.8, step * 0.02)));
                p.drawEllipse(c, radius, radius);
                p.setPen(Qt::NoPen);
            }

            if (x == last.x() && y == last.y()) {
                p.setBrush(QColor(0xe0, 0x4b, 0x4b));
                p.setPen(Qt::NoPen);
                p.drawEllipse(c, step * 0.085, step * 0.085);
            }
        }
    }

    // 禁手提示
    if (!forbidden_.isEmpty()) {
        QPen pen(QColor(0xd8, 0x3a, 0x3a, 225));
        pen.setWidthF(qMax(1.6, step * 0.045));
        pen.setCapStyle(Qt::RoundCap);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        const qreal d = step * 0.17;
        for (int key : forbidden_) {
            const int x = key % 100;
            const int y = key / 100;
            const QPointF c = centerOf(x, y);
            p.drawLine(c + QPointF(-d, -d), c + QPointF(d, d));
            p.drawLine(c + QPointF(d, -d), c + QPointF(-d, d));
        }
    }

    // 分析候选点
    if (!candidates_.empty()) {
        QFont f = font();
        f.setPointSizeF(qMax(8.0, qMin(13.0, step * 0.36)));
        f.setBold(true);
        p.setFont(f);
        for (const Candidate &cd : candidates_) {
            if (!board_->inBounds(cd.x, cd.y))
                continue;
            const QPointF c = centerOf(cd.x, cd.y);
            QColor col = cd.rank == 1 ? QColor(0x2f, 0x9f, 0x5f, 230) : QColor(0x2f, 0x6f, 0xd8, 210);
            p.setPen(QPen(col, qMax(1.5, step * 0.05)));
            p.setBrush(QColor(col.red(), col.green(), col.blue(), 45));
            p.drawEllipse(c, radius * 0.92, radius * 0.92);
            p.setPen(QColor(0x10, 0x10, 0x10));
            const QString tag = QString::number(cd.rank);
            p.drawText(QRectF(c.x() - radius, c.y() - radius, radius * 2, radius * 2), Qt::AlignCenter, tag);
            if (cd.score != 0) {
                QFont sf = font();
                sf.setPointSizeF(qMax(6.0, qMin(9.0, step * 0.24)));
                sf.setBold(false);
                p.setFont(sf);
                p.setPen(darkTheme_ ? QColor(0xff, 0xe0, 0x80) : QColor(0x8a, 0x5a, 0x00));
                const QString sc = (cd.score > 0 ? QStringLiteral("+") : QString()) + QString::number(cd.score);
                p.drawText(QRectF(c.x() - radius, c.y() + radius * 0.15, radius * 2, radius), Qt::AlignCenter, sc);
                p.setFont(f);
            }
        }
    }

    // 悬停预览
    if (interactive_ && hover_.x() >= 0 && board_->isEmpty(hover_.x(), hover_.y())) {
        const QPointF c = centerOf(hover_.x(), hover_.y());
        QPen guide(QColor(0x1f, 0x6f, 0xeb, 90));
        guide.setWidthF(qMax(1.0, step * 0.02));
        p.setPen(guide);
        p.drawLine(QPointF(area.left() + step * 0.5, c.y()), QPointF(area.right() - step * 0.5, c.y()));
        p.drawLine(QPointF(c.x(), area.top() + step * 0.5), QPointF(c.x(), area.bottom() - step * 0.5));

        QRadialGradient g(c - QPointF(radius * 0.35, radius * 0.40), radius * 1.7);
        if (humanStone_ == Stone::Black) {
            g.setColorAt(0.0, QColor(0x60, 0x60, 0x60, 150));
            g.setColorAt(1.0, QColor(0x10, 0x10, 0x10, 150));
        } else {
            g.setColorAt(0.0, QColor(0xff, 0xff, 0xff, 190));
            g.setColorAt(1.0, QColor(0xc8, 0xc8, 0xc8, 180));
        }
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawEllipse(c, radius, radius);
    }

    // 键盘光标
    if (hasFocusRing_ && board_->inBounds(cursor_.x(), cursor_.y())) {
        QPen ring(QColor(0x1f, 0x6f, 0xeb, 230));
        ring.setWidthF(qMax(1.5, step * 0.04));
        ring.setStyle(Qt::DashLine);
        p.setPen(ring);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(centerOf(cursor_.x(), cursor_.y()), radius + step * 0.05, radius + step * 0.05);
    }

    // 棋谱选中的点
    if (highlight_.x() >= 0 && board_->inBounds(highlight_.x(), highlight_.y())) {
        QPen ring(QColor(0xff, 0xa8, 0x1a, 235));
        ring.setWidthF(qMax(2.0, step * 0.055));
        p.setPen(ring);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(centerOf(highlight_.x(), highlight_.y()), radius + step * 0.09,
                      radius + step * 0.09);
    }

    // 获胜连珠高亮
    if (winLine_.size() >= 5) {
        QPen pen(QColor(0x2f, 0xbf, 0x6f, 235));
        pen.setWidthF(qMax(3.0, step * 0.09));
        pen.setCapStyle(Qt::RoundCap);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        const QPointF a = centerOf(winLine_.front().x(), winLine_.front().y());
        const QPointF b = centerOf(winLine_.back().x(), winLine_.back().y());
        p.drawLine(a, b);

        QPen ring(QColor(0x2f, 0xbf, 0x6f, 200));
        ring.setWidthF(qMax(1.5, step * 0.035));
        p.setPen(ring);
        for (const QPoint &pt : winLine_)
            p.drawEllipse(centerOf(pt.x(), pt.y()), radius + step * 0.08, radius + step * 0.08);
    }

    // 结果横幅
    if (!resultText_.isEmpty()) {
        QFont f = font();
        f.setPointSizeF(qMax(12.0, qMin(26.0, area.width() * 0.042)));
        f.setBold(true);
        p.setFont(f);
        const QFontMetricsF fm(f);
        const qreal tw = fm.horizontalAdvance(resultText_);
        const qreal th = fm.height();
        const qreal bw = tw + step * 1.1;
        const qreal bh = th + step * 0.45;
        const QRectF banner(area.center().x() - bw / 2.0, area.top() + step * 0.6, bw, bh);
        QColor bg = resultPositive_ ? QColor(0x1f, 0x7a, 0x4d, 225) : QColor(0x8f, 0x2c, 0x2c, 225);
        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRoundedRect(banner, bh / 2.0, bh / 2.0);
        p.setPen(QColor(0xff, 0xff, 0xff));
        p.drawText(banner, Qt::AlignCenter, resultText_);
    }
}

void BoardWidget::mouseMoveEvent(QMouseEvent *event)
{
    const QPoint cell = cellAt(event->pos());
    if (cell != hover_) {
        hover_ = cell;
        emit hoverChanged(cell.x(), cell.y());
        update();
    }
    QWidget::mouseMoveEvent(event);
}

void BoardWidget::mousePressEvent(QMouseEvent *event)
{
    setFocus(Qt::MouseFocusReason);
    if (interactive_ && event->button() == Qt::LeftButton && board_) {
        const QPoint cell = cellAt(event->pos());
        if (cell.x() >= 0) {
            cursor_ = cell;
            if (board_->isEmpty(cell.x(), cell.y()))
                emit pointClicked(cell.x(), cell.y());
        }
    }
    QWidget::mousePressEvent(event);
}

void BoardWidget::leaveEvent(QEvent *event)
{
    if (hover_.x() >= 0) {
        hover_ = QPoint(-1, -1);
        emit hoverChanged(-1, -1);
        update();
    }
    QWidget::leaveEvent(event);
}

void BoardWidget::keyPressEvent(QKeyEvent *event)
{
    if (!board_) {
        QWidget::keyPressEvent(event);
        return;
    }
    const int n = board_->size();
    int x = cursor_.x();
    int y = cursor_.y();
    switch (event->key()) {
    case Qt::Key_Left:  --x; break;
    case Qt::Key_Right: ++x; break;
    case Qt::Key_Up:    --y; break;
    case Qt::Key_Down:  ++y; break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Space:
        if (interactive_ && board_->isEmpty(x, y)) {
            emit pointClicked(x, y);
            event->accept();
            return;
        }
        break;
    default:
        QWidget::keyPressEvent(event);
        return;
    }
    x = qBound(0, x, n - 1);
    y = qBound(0, y, n - 1);
    if (x != cursor_.x() || y != cursor_.y()) {
        cursor_ = QPoint(x, y);
        emit cursorMoved(x, y);
        update();
    }
    event->accept();
}

void BoardWidget::focusInEvent(QFocusEvent *event)
{
    hasFocusRing_ = true;
    update();
    QWidget::focusInEvent(event);
}

void BoardWidget::focusOutEvent(QFocusEvent *event)
{
    hasFocusRing_ = false;
    update();
    QWidget::focusOutEvent(event);
}

