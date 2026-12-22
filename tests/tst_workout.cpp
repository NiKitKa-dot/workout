#include <QtTest/QtTest>
#include <QTemporaryDir>
#include <QDate>
#include "workout.h"
#include "workoutstore.h"

class TestWorkout : public QObject
{
    Q_OBJECT

private slots:
    void maxWeight_normalSets()
    {
        Workout w(QDate(2026, 12, 1), "Жим лёжа", {"80x8", "85x6", "90x5"});
        QCOMPARE(w.maxWeightKg(), 90.0);
    }

    void maxWeight_emptyAndInvalid()
    {
        Workout wEmpty(QDate(2026, 12, 1), "Планка", {});
        QCOMPARE(wEmpty.maxWeightKg(), 0.0);

        Workout wInvalid(QDate(2026, 12, 1), "Бег", {"abc", "разминка"});
        QCOMPARE(wInvalid.maxWeightKg(), 0.0);
    }

    void store_crudOperations()
    {
        WorkoutStore store;
        QCOMPARE(store.count(), 0);

        store.add(Workout(QDate(2026, 12, 1), "Жим лёжа", {"80x8"}));
        QCOMPARE(store.count(), 1);
        QCOMPARE(store.at(0).exercise, QString("Жим лёжа"));

        store.update(0, Workout(QDate(2026, 12, 2), "Приседания", {"120x6"}));
        QCOMPARE(store.at(0).exercise, QString("Приседания"));
        QCOMPARE(store.at(0).maxWeightKg(), 120.0);

        store.removeAt(0);
        QCOMPARE(store.count(), 0);
    }

    void store_jsonSaveAndLoad()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("workouts_test.json");

        WorkoutStore out;
        out.add(Workout(QDate(2026, 11, 10), "Тяга в наклоне", {"70x10", "75x8"}));
        QVERIFY(out.save(path));

        WorkoutStore in;
        QVERIFY(in.load(path));
        QCOMPARE(in.count(), 1);
        QCOMPARE(in.at(0).exercise, QString("Тяга в наклоне"));
        QCOMPARE(in.at(0).maxWeightKg(), 75.0);
    }

    void store_csvExportAndImport()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("workouts_test.csv");

        WorkoutStore out;
        out.add(Workout(QDate(2026, 11, 15), "Жим лёжа", {"80x8", "85x6"}));
        QString err;
        QVERIFY(out.exportCsv(path, &err));

        WorkoutStore in;
        QVERIFY(in.importCsv(path));
        QCOMPARE(in.count(), 1);
        QCOMPARE(in.at(0).exercise, QString("Жим лёжа"));
    }
};

QTEST_MAIN(TestWorkout)
#include "tst_workout.moc"
