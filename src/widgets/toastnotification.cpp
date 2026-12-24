#include "toastnotification.h"
#include <QHBoxLayout>
#include <QPropertyAnimation>

ToastNotification::ToastNotification(QWidget *parent)
    : QFrame(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setObjectName("toastNotification");

    QHBoxLayout *layout = new QHBoxLayout(this);
    layout->setContentsMargins(16, 10, 16, 10);

    m_label = new QLabel(this);
    m_label->setStyleSheet("color: white; font-weight: bold; font-size: 13px; background: transparent;");
    layout->addWidget(m_label);

    m_opacity = new QGraphicsOpacityEffect(this);
    setGraphicsEffect(m_opacity);

    m_hideTimer = new QTimer(this);
    m_hideTimer->setSingleShot(true);
    connect(m_hideTimer, &QTimer::timeout, this, [this]() {
        QPropertyAnimation *fadeOut = new QPropertyAnimation(m_opacity, "opacity", this);
        fadeOut->setDuration(350);
        fadeOut->setStartValue(1.0);
        fadeOut->setEndValue(0.0);
        connect(fadeOut, &QPropertyAnimation::finished, this, &QWidget::hide);
        fadeOut->start(QAbstractAnimation::DeleteWhenStopped);
    });

    hide();
}

void ToastNotification::showMessage(const QString &text, bool isWarning)
{
    m_hideTimer->stop();
    m_label->setText(text);

    QString bg = isWarning ? "#e53935" : "#00c853";
    setStyleSheet(QString("QFrame#toastNotification { background-color: %1; border-radius: 18px; }").arg(bg));

    adjustSize();
    if (parentWidget()) {
        int x = (parentWidget()->width() - width()) / 2;
        int endY = parentWidget()->height() - height() - 68;
        int startY = endY + 20;

        move(x, startY);
        m_opacity->setOpacity(0.0);
        show();
        raise();

        QPropertyAnimation *posAnim = new QPropertyAnimation(this, "pos", this);
        posAnim->setDuration(300);
        posAnim->setStartValue(QPoint(x, startY));
        posAnim->setEndValue(QPoint(x, endY));
        posAnim->setEasingCurve(QEasingCurve::OutBack);

        QPropertyAnimation *fadeIn = new QPropertyAnimation(m_opacity, "opacity", this);
        fadeIn->setDuration(250);
        fadeIn->setStartValue(0.0);
        fadeIn->setEndValue(1.0);

        m_animGroup = new QParallelAnimationGroup(this);
        m_animGroup->addAnimation(posAnim);
        m_animGroup->addAnimation(fadeIn);
        m_animGroup->start(QAbstractAnimation::DeleteWhenStopped);
    }

    m_hideTimer->start(2400);
}
