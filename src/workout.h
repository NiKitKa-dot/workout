/**
 * @file workout.h
 * @brief Заголовочный файл модели данных тренировки.
 *
 * @struct Workout
 * Хранит дату, название упражнения и список подходов одной тренировки,
 * а также предоставляет методы парсинга и вычисления максимального веса.
 */


#ifndef WORKOUT_H
#define WORKOUT_H

#include <QString>
#include <QDate>
#include <QList>

// Одна запись дневника: тренировка за день.
// Подходы хранятся построчно ("80 x 8", "85 x 6" — вес x повторения),
// чтобы из них можно было посчитать максимальный вес для графика прогресса.
struct Workout
{
    QDate date;                 // дата тренировки
    QString exercise;           // упражнение
    QList<QString> sets;        // подходы, каждый в формате "вес x повторы"

    Workout() = default;
    Workout(const QDate &d, const QString &ex, const QList<QString> &s)
        : date(d), exercise(ex), sets(s) {}

    // Максимальный рабочий вес (кг) по всем подходам — точка для графика.
    double maxWeightKg() const;

    // Человекочитаемое представление для таблицы: "3x8 (сеты)" -> "80 кг макс."
    QString setsToString() const;   // "80x8, 85x6"
};

#endif // WORKOUT_H
