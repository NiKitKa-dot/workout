
/**
 * @file progresschartwidget.h
 * @brief Заголовочный файл кастомного виджета графика прогресса.
 *
 * @class ProgressChartWidget
 * Отрисовывает график максимальных рабочих весов с помощью QPainter
 * (кривая Безье, градиент, сетка, hover-подсказка) и анимирует его
 * появление слева направо через QVariantAnimation.
 */


#ifndef PROGRESSCHARTWIDGET_H
#define PROGRESSCHARTWIDGET_H

#include <QWidget>
#include <QList>
#include <QPointF>
#include <QVariantAnimation>
#include "workout.h"

class ProgressChartWidget : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal animProgress READ animProgress WRITE setAnimProgress)
    Q_PROPERTY(bool darkTheme READ isDarkTheme WRITE setDarkTheme)

public:
    explicit ProgressChartWidget(QWidget *parent = nullptr);

    void setData(const QList<Workout> &workouts, const QString &exerciseFilter = QString());

    qreal animProgress() const { return m_animProgress; }
    void setAnimProgress(qreal p);

    bool isDarkTheme() const { return m_darkTheme; }
    void setDarkTheme(bool dark);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    struct DataPoint {
        QDate date;
        QString exercise;
        double weight;
        QString setsInfo;
        QPointF screenPos;
    };

    void rebuildPoints();
    void startDrawAnimation();

    QList<Workout> m_rawWorkouts;
    QString m_filter;
    QList<DataPoint> m_points;

    qreal m_animProgress = 1.0;
    int m_hoveredIndex = -1;
    bool m_darkTheme = false;

    QVariantAnimation *m_drawAnim = nullptr;
};

#endif // PROGRESSCHARTWIDGET_H
