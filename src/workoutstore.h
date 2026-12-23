/**
 * @file workoutstore.h
 * @brief Заголовочный файл хранилища данных тренировок.
 *
 * @class WorkoutStore
 * Наследник QObject, реализующий CRUD-операции, хранение в локальной базе
 * данных SQLite, резервную сериализацию в JSON, экспорт/импорт CSV
 * и уведомление интерфейса через сигнал modelChanged().
 */


#ifndef WORKOUTSTORE_H
#define WORKOUTSTORE_H

#include <QObject>
#include <QList>
#include "workout.h"

// Хранилище тренировок: CRUD + персистентность (JSON) + экспорт/импорт CSV.
// Отделяем данные от UI, чтобы потом легко подключить график прогресса.
class WorkoutStore : public QObject
{
    Q_OBJECT
public:
    explicit WorkoutStore(QObject *parent = nullptr);



    bool initSqlite();
    bool loadFromSqlite();
    bool saveToSqlite() const;


    // ----- C/R/U/D -----------------------------------------------------
    void add(const Workout &w);                       // Create
    bool update(int index, const Workout &w);         // Update
    bool removeAt(int index);                         // Delete
    const Workout &at(int index) const;               // Read
    int count() const { return m_items.size(); }
    const QList<Workout> &items() const { return m_items; }

    // ----- Персистентность ----------------------------------------------
    QString defaultFilePath() const;                  // ~/.local/share/... /workouts.json
    bool load(const QString &path);                   // JSON
    bool save(const QString &path) const;             // JSON

    // ----- CSV ------------------------------------------------------------
    // Формат: одна строка на подход: Дата;Упражнение;Подход(№);Вес(кг);Повторы
    bool exportCsv(const QString &path, QString *errorOut = nullptr) const;
    bool importCsv(const QString &path, QString *errorOut = nullptr);

signals:
    void modelChanged();   // любой CRUD — таблица/график обновляются

private:
    static void processCsvLine(const QString &line, QList<Workout> &into);

    QList<Workout> m_items;
};

#endif // WORKOUTSTORE_H
