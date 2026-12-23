/**
 * @file toastnotification.h
 * @brief Заголовочный файл всплывающих уведомлений (toast).
 *
 * @class ToastNotification
 * Показывает временные информационные сообщения поверх главного окна
 * с параллельной анимацией позиции и прозрачности.
 */


#ifndef TOASTNOTIFICATION_H
#define TOASTNOTIFICATION_H

#include <QFrame>
#include <QLabel>
#include <QGraphicsOpacityEffect>
#include <QParallelAnimationGroup>
#include <QTimer>

class ToastNotification : public QFrame
{
    Q_OBJECT
public:
    explicit ToastNotification(QWidget *parent);
    void showMessage(const QString &text, bool isWarning = false);

private:
    QLabel *m_label;
    QGraphicsOpacityEffect *m_opacity;
    QParallelAnimationGroup *m_animGroup;
    QTimer *m_hideTimer;
};

#endif // TOASTNOTIFICATION_H
