#include "progresschartwidget.h"

#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QtMath>
#include <algorithm>

ProgressChartWidget::ProgressChartWidget(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setMinimumHeight(240);

    m_drawAnim = new QVariantAnimation(this);
    m_drawAnim->setDuration(750);
    m_drawAnim->setStartValue(0.0);
    m_drawAnim->setEndValue(1.0);
    m_drawAnim->setEasingCurve(QEasingCurve::OutCubic);

    connect(m_drawAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &val) {
        setAnimProgress(val.toReal());
    });
}

void ProgressChartWidget::setData(const QList<Workout> &workouts, const QString &exerciseFilter)
{
    m_rawWorkouts = workouts;
    m_filter = exerciseFilter;
    m_hoveredIndex = -1;
    rebuildPoints();
    startDrawAnimation();
}

void ProgressChartWidget::setAnimProgress(qreal p)
{
    m_animProgress = p;
    update();
}

void ProgressChartWidget::setDarkTheme(bool dark)
{
    if (m_darkTheme == dark)
        return;
    m_darkTheme = dark;
    update();
}

void ProgressChartWidget::startDrawAnimation()
{
    m_drawAnim->stop();
    m_animProgress = 0.0;
    m_drawAnim->start();
}

void ProgressChartWidget::rebuildPoints()
{
    m_points.clear();
    QList<Workout> sorted = m_rawWorkouts;
    std::sort(sorted.begin(), sorted.end(), [](const Workout &a, const Workout &b) {
        return a.date < b.date;
    });

    for (const Workout &w : sorted) {
        if (!m_filter.isEmpty() && w.exercise.compare(m_filter, Qt::CaseInsensitive) != 0)
            continue;
        double maxW = w.maxWeightKg();
        if (maxW <= 0.0)
            continue;

        DataPoint pt;
        pt.date = w.date;
        pt.exercise = w.exercise;
        pt.weight = maxW;
        pt.setsInfo = w.setsToString();
        m_points.append(pt);
    }
}

void ProgressChartWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // Палитра в зависимости от темы
    const QColor bgColor     = m_darkTheme ? QColor(30, 32, 38)    : QColor(255, 255, 255);
    const QColor borderColor = m_darkTheme ? QColor(55, 60, 72)    : QColor(224, 228, 235);
    const QColor gridColor   = m_darkTheme ? QColor(45, 49, 58)    : QColor(240, 243, 248);
    const QColor textColor   = m_darkTheme ? QColor(210, 215, 225) : QColor(60, 68, 82);
    const QColor mutedColor  = m_darkTheme ? QColor(130, 138, 155) : QColor(140, 148, 162);
    const QColor lineColor   = QColor(33, 150, 243);
    const QColor accentColor = QColor(0, 200, 83);

    // Фон карточки графика
    QRectF cardRect = rect().adjusted(2, 2, -2, -2);
    p.setPen(QPen(borderColor, 1.5));
    p.setBrush(bgColor);
    p.drawRoundedRect(cardRect, 12, 12);

    if (m_points.isEmpty()) {
        p.setPen(mutedColor);
        QFont f = font();
        f.setPointSize(f.pointSize() + 1);
        p.setFont(f);
        p.drawText(cardRect, Qt::AlignCenter, tr("Недостаточно данных для построения графика"));
        return;
    }

    const qreal leftPad = 58.0;
    const qreal rightPad = 24.0;
    const qreal topPad = 28.0;
    const qreal bottomPad = 42.0;

    QRectF plotRect(cardRect.left() + leftPad,
                    cardRect.top() + topPad,
                    cardRect.width() - leftPad - rightPad,
                    cardRect.height() - topPad - bottomPad);

    if (plotRect.width() <= 20 || plotRect.height() <= 20)
        return;

    // Поиск min / max веса
    double minW = m_points.first().weight;
    double maxW = m_points.first().weight;
    for (const auto &pt : m_points) {
        minW = qMin(minW, pt.weight);
        maxW = qMax(maxW, pt.weight);
    }
    if (qFuzzyCompare(minW, maxW)) {
        minW = qMax(0.0, minW - 10.0);
        maxW += 10.0;
    } else {
        double margin = (maxW - minW) * 0.15;
        minW = qMax(0.0, minW - margin);
        maxW += margin;
    }

    // Горизонтальная сетка и подписи оси Y (4 шага)
    const int gridSteps = 4;
    QFont axisFont = font();
    axisFont.setPointSize(qMax(8, axisFont.pointSize() - 1));
    p.setFont(axisFont);

    for (int i = 0; i <= gridSteps; ++i) {
        qreal ratio = static_cast<qreal>(i) / gridSteps;
        qreal y = plotRect.bottom() - ratio * plotRect.height();
        double val = minW + ratio * (maxW - minW);

        p.setPen(QPen(gridColor, 1, Qt::DashLine));
        p.drawLine(QPointF(plotRect.left(), y), QPointF(plotRect.right(), y));

        p.setPen(mutedColor);
        p.drawText(QRectF(cardRect.left() + 4, y - 10, leftPad - 10, 20),
                   Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(val, 'f', 0) + tr(" кг"));
    }

    // Расчёт координат точек
    const int n = m_points.size();
    for (int i = 0; i < n; ++i) {
        qreal x = (n == 1)
        ? plotRect.center().x()
        : plotRect.left() + (static_cast<qreal>(i) / (n - 1)) * plotRect.width();
        qreal normY = (m_points[i].weight - minW) / (maxW - minW);
        qreal y = plotRect.bottom() - normY * plotRect.height();
        m_points[i].screenPos = QPointF(x, y);

        // Подписи дат по оси X (прореживаем, если точек много)
        int step = qMax(1, n / 6);
        if (i % step == 0 || i == n - 1) {
            p.setPen(mutedColor);
            p.drawText(QRectF(x - 32, plotRect.bottom() + 8, 64, 20),
                       Qt::AlignCenter,
                       m_points[i].date.toString("dd.MM"));
        }
    }

    // Клиппинг по горизонтали для плавной анимации появления слева направо
    p.save();
    qreal revealWidth = plotRect.width() * m_animProgress;
    p.setClipRect(QRectF(plotRect.left() - 10, cardRect.top(), revealWidth + 20, cardRect.height()));

    if (n >= 2) {
        // Плавная кривая Безье (Catmull-Rom / кубический сплайн)
        QPainterPath linePath(m_points[0].screenPos);
        for (int i = 0; i < n - 1; ++i) {
            QPointF p1 = m_points[i].screenPos;
            QPointF p2 = m_points[i + 1].screenPos;
            qreal midX = (p1.x() + p2.x()) / 2.0;
            linePath.cubicTo(QPointF(midX, p1.y()), QPointF(midX, p2.y()), p2);
        }

        // Градиентная заливка под графиком
        QPainterPath areaPath = linePath;
        areaPath.lineTo(m_points.last().screenPos.x(), plotRect.bottom());
        areaPath.lineTo(m_points.first().screenPos.x(), plotRect.bottom());
        areaPath.closeSubpath();

        QLinearGradient areaGrad(0, plotRect.top(), 0, plotRect.bottom());
        QColor topGrad = lineColor;
        topGrad.setAlpha(m_darkTheme ? 75 : 55);
        QColor botGrad = lineColor;
        botGrad.setAlpha(0);
        areaGrad.setColorAt(0.0, topGrad);
        areaGrad.setColorAt(1.0, botGrad);

        p.setPen(Qt::NoPen);
        p.setBrush(areaGrad);
        p.drawPath(areaPath);

        // Сама линия прогресса
        QLinearGradient strokeGrad(plotRect.left(), 0, plotRect.right(), 0);
        strokeGrad.setColorAt(0.0, lineColor);
        strokeGrad.setColorAt(1.0, accentColor);

        p.setPen(QPen(strokeGrad, 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawPath(linePath);
    }

    // Отрисовка узлов (точек)
    for (int i = 0; i < n; ++i) {
        const bool hovered = (i == m_hoveredIndex);
        qreal r = hovered ? 6.5 : 4.5;

        p.setPen(QPen(bgColor, 2.0));
        p.setBrush(hovered ? accentColor : lineColor);
        p.drawEllipse(m_points[i].screenPos, r, r);
    }

    p.restore();

    // Всплывающая подсказка (Tooltip) при наведении на точку
    if (m_hoveredIndex >= 0 && m_hoveredIndex < n) {
        const DataPoint &pt = m_points[m_hoveredIndex];
        QString title = QString("%1 — %2 кг").arg(pt.exercise).arg(pt.weight);
        QString sub   = QString("%1 (%2)").arg(pt.date.toString("dd.MM.yyyy"), pt.setsInfo);

        QFont tipFont = font();
        tipFont.setBold(true);
        QFontMetrics fm(tipFont);
        int boxW = qMax(fm.horizontalAdvance(title), fm.horizontalAdvance(sub)) + 20;
        int boxH = 44;

        qreal bx = pt.screenPos.x() - boxW / 2.0;
        qreal by = pt.screenPos.y() - boxH - 12;
        bx = qBound(cardRect.left() + 6, bx, cardRect.right() - boxW - 6);
        if (by < cardRect.top() + 6)
            by = pt.screenPos.y() + 12;

        QRectF tipRect(bx, by, boxW, boxH);
        p.setPen(QPen(lineColor, 1.2));
        p.setBrush(m_darkTheme ? QColor(42, 46, 56, 240) : QColor(255, 255, 255, 245));
        p.drawRoundedRect(tipRect, 8, 8);

        p.setFont(tipFont);
        p.setPen(textColor);
        p.drawText(tipRect.adjusted(10, 4, -10, -20), Qt::AlignLeft | Qt::AlignVCenter, title);

        tipFont.setBold(false);
        tipFont.setPointSize(qMax(8, tipFont.pointSize() - 1));
        p.setFont(tipFont);
        p.setPen(mutedColor);
        p.drawText(tipRect.adjusted(10, 20, -10, -4), Qt::AlignLeft | Qt::AlignVCenter, sub);
    }
}

void ProgressChartWidget::mouseMoveEvent(QMouseEvent *event)
{
    int closest = -1;
    qreal minDist = 18.0; // радиус срабатывания в пикселях

    for (int i = 0; i < m_points.size(); ++i) {
        qreal dist = QLineF(event->pos(), m_points[i].screenPos).length();
        if (dist < minDist) {
            minDist = dist;
            closest = i;
        }
    }

    if (closest != m_hoveredIndex) {
        m_hoveredIndex = closest;
        setCursor(closest >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
}

void ProgressChartWidget::leaveEvent(QEvent *)
{
    if (m_hoveredIndex != -1) {
        m_hoveredIndex = -1;
        setCursor(Qt::ArrowCursor);
        update();
    }
}
