#include "animatedheader.h"

#include <QVariantAnimation>
#include <QPainter>
#include <QPaintEvent>
#include <QFont>

AnimatedHeader::AnimatedHeader(QWidget *parent)
    : AnimatedHeader(QObject::tr("Дневник тренировок"), parent)
{
}

AnimatedHeader::AnimatedHeader(const QString &title, QWidget *parent)
    : QFrame(parent)
    , m_title(title)
    , m_colorStart(33, 150, 243)   // material blue
    , m_colorEnd(0, 200, 83)       // accent green
{
    setFixedHeight(64);
    startAnimation();
}

void AnimatedHeader::setGradientOffset(qreal offset)
{
    if (qFuzzyCompare(m_gradientOffset, offset))
        return;
    m_gradientOffset = offset;
    update(); // коалится Qt перед следующим проходом event loop
}

void AnimatedHeader::setAnimated(bool on)
{
    if (on && !m_offsetAnim)
        startAnimation();
    if (!on && m_offsetAnim)
        m_offsetAnim->stop();
}

void AnimatedHeader::setColors(const QColor &start, const QColor &end)
{
    m_colorStart = start;
    m_colorEnd = end;
    update();
}


void AnimatedHeader::startAnimation()
{
    if (m_offsetAnim)
        return;

    // Бесконечный цикл: сдвиг градиента 0 -> 1 с плавным «разгоном»
    m_offsetAnim = new QVariantAnimation(this);
    m_offsetAnim->setDuration(4000);              // мс на один цикл
    m_offsetAnim->setStartValue(0.0);
    m_offsetAnim->setEndValue(1.0);
    m_offsetAnim->setLoopCount(-1);               // бесконечно
    m_offsetAnim->setEasingCurve(QEasingCurve::InOutSine);

    connect(m_offsetAnim, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &v) { setGradientOffset(v.toReal()); });

    m_offsetAnim->start();
}

void AnimatedHeader::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // Градиент со сдвигом фазы — «бегущая» волна цвета
    const qreal w = width();
    QLinearGradient grad(0, 0, w, 0);
    const qreal off = m_gradientOffset;
    grad.setColorAt(qBound(0.0, off, 1.0), m_colorStart);
    grad.setColorAt(qBound(0.0, off + 0.5, 1.0), m_colorEnd);
    grad.setColorAt(qBound(0.0, off + 1.0, 1.0), m_colorStart);
    grad.setCoordinateMode(QGradient::ObjectBoundingMode);

    p.fillRect(rect(), grad);

    QFont f = font();
    f.setPointSize(f.pointSize() + 4);
    f.setBold(true);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(rect().adjusted(16, 0, -16, 0), Qt::AlignVCenter | Qt::AlignLeft, m_title);
}
