/**
 * @file workoutdialog.h
 * @brief Заголовочный файл диалога добавления и редактирования тренировки.
 *
 * @class WorkoutDialog
 * Модальное окно с вводом даты, названия упражнения и списка подходов,
 * валидацией пользовательского ввода и плавной анимацией появления.
 */



#ifndef WORKOUTDIALOG_H
#define WORKOUTDIALOG_H

#include <QDialog>
#include "workout.h"

QT_BEGIN_NAMESPACE
class QDateEdit;
class QLineEdit;
class QTextEdit;
QT_END_NAMESPACE

// Диалог добавления/редактирования тренировки.
// Подходы вводятся построчно: "вес x повторы", например "80x8".
class WorkoutDialog : public QDialog
{
    Q_OBJECT
public:
    explicit WorkoutDialog(QWidget *parent = nullptr);

    void setWorkout(const Workout &w);   // режим редактирования
    Workout workout() const;             // результат (валидация внутри)

private slots:
    void validateAndAccept();

private:
    QDateEdit *m_date;
    QLineEdit *m_exercise;
    QTextEdit *m_sets;
};

#endif // WORKOUTDIALOG_H
