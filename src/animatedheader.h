#ifndef ANIMATEDHEADER_H
#define ANIMATEDHEADER_H

#include <QFrame>
#include <QLinearGradient>
#include <QColor>

QT_BEGIN_NAMESPACE
class QPropertyAnimation;
class QVariantAnimation;
QT_END_NAMESPACE

// ---------------------------------------------------------------------------
// AnimatedHeader — декоративная шапка окна с «бегущим» градиентом.
//
// Анимация реализована через QVariantAnimation: значение сдвига градиента
// НЕ является свойством QWidget, поэтому это канонический случай применения
// QVariantAnimation (см. рекомендации по встроенным механизмам анимации Qt).
// QVariantAnimation синхронизирован с внутренним таймером событий Qt и
// использует easing-кривые, что даёт плавное движение без ручного расчёта
// кадров на QTimer::timeout.
//
// Отрисовка покадрово обновляется через update() — Qt сама коалит запросы
// перерисовки перед следующим event-loop проходом (аналог requestUpdate()).
// ---------------------------------------------------------------------------
class AnimatedHeader : public QFrame
{
    Q_OBJECT
    Q_PROPERTY(qreal gradientOffset READ gradientOffset WRITE setGradientOffset)

public:
    explicit AnimatedHeader(QWidget *parent = nullptr);
    explicit AnimatedHeader(const QString &title, QWidget *parent = nullptr);

    qreal gradientOffset() const { return m_gradientOffset; }
    void setGradientOffset(qreal offset);
    void setColors(const QColor &start, const QColor &end);
    void setAnimated(bool on);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void startAnimation();

    QString m_title;
    qreal   m_gradientOffset = 0.0;   // фаза движения градиента [0..1]
    QColor  m_colorStart;
    QColor  m_colorEnd;
    QVariantAnimation *m_offsetAnim = nullptr;
};

#endif // ANIMATEDHEADER_H
