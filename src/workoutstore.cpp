#include "workoutstore.h"
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTextStream>
#include <QStringList>

WorkoutStore::WorkoutStore(QObject *parent)
    : QObject(parent)
{
}
bool WorkoutStore::initSqlite()
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);

    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName(dir + "/workouts.db");
    if (!db.open()) {
        qWarning() << "Ошибка открытия SQLite:" << db.lastError().text();
        return false;
    }

    QSqlQuery q;
    return q.exec(R"(
        CREATE TABLE IF NOT EXISTS workouts (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            date TEXT NOT NULL,
            exercise TEXT NOT NULL,
            sets_text TEXT NOT NULL
        )
    )");
}

bool WorkoutStore::loadFromSqlite()
{
    if (!QSqlDatabase::database().isOpen() && !initSqlite())
        return false;

    m_items.clear();
    QSqlQuery q("SELECT date, exercise, sets_text FROM workouts ORDER BY date ASC");
    while (q.next()) {
        Workout w;
        w.date = QDate::fromString(q.value(0).toString(), Qt::ISODate);
        w.exercise = q.value(1).toString();
        const QString setsStr = q.value(2).toString();
        if (!setsStr.isEmpty())
            w.sets = setsStr.split('|', Qt::SkipEmptyParts);
        m_items.append(w);
    }
    emit modelChanged();
    return true;
}

bool WorkoutStore::saveToSqlite() const
{
    if (!QSqlDatabase::database().isOpen())
        return false;

    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();
    QSqlQuery q;
    q.exec("DELETE FROM workouts");

    q.prepare("INSERT INTO workouts (date, exercise, sets_text) VALUES (?, ?, ?)");
    for (const Workout &w : m_items) {
        q.addBindValue(w.date.toString(Qt::ISODate));
        q.addBindValue(w.exercise);
        q.addBindValue(w.sets.join('|'));
        q.exec();
    }
    return db.commit();
}

// ---------------------------------------------------------------------------
// CRUD
// ---------------------------------------------------------------------------
void WorkoutStore::add(const Workout &w)
{
    m_items.append(w);
    emit modelChanged();
}

bool WorkoutStore::update(int index, const Workout &w)
{
    if (index < 0 || index >= m_items.size())
        return false;
    m_items[index] = w;
    emit modelChanged();
    return true;
}

bool WorkoutStore::removeAt(int index)
{
    if (index < 0 || index >= m_items.size())
        return false;
    m_items.removeAt(index);
    emit modelChanged();
    return true;
}

const Workout &WorkoutStore::at(int index) const
{
    return m_items.at(index);
}

// ---------------------------------------------------------------------------
// Персистентность: JSON в стандартной директории данных приложения.
// Работает одинаково на Desktop / Android / iOS (QStandardPaths).
// ---------------------------------------------------------------------------
QString WorkoutStore::defaultFilePath() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty())
        dir = QDir::homePath() + QStringLiteral("/.workout");
    QDir().mkpath(dir);
    return dir + QStringLiteral("/workouts.json");
}

bool WorkoutStore::load(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        // Файла ещё нет — это не ошибка, стартуем с пустого списка.
        m_items.clear();
        emit modelChanged();
        return QFileInfo::exists(path) ? false : true;
    }

    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isArray())
        return false;

    m_items.clear();
    const QJsonArray arr = doc.array();
    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        Workout w;
        w.date = QDate::fromString(o.value(QStringLiteral("date")).toString(),
                                   Qt::ISODate);
        w.exercise = o.value(QStringLiteral("exercise")).toString();
        const QJsonArray sets = o.value(QStringLiteral("sets")).toArray();
        for (const QJsonValue &s : sets)
            w.sets << s.toString();
        m_items.append(w);
    }
    emit modelChanged();
    return true;
}

bool WorkoutStore::save(const QString &path) const
{
    QJsonArray arr;
    for (const Workout &w : m_items) {
        QJsonObject o;
        o.insert(QStringLiteral("date"), w.date.toString(Qt::ISODate));
        o.insert(QStringLiteral("exercise"), w.exercise);
        QJsonArray sets;
        for (const QString &s : w.sets)
            sets.append(s);
        o.insert(QStringLiteral("sets"), sets);
        arr.append(o);
    }

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    f.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
    return true;
}

// ---------------------------------------------------------------------------
// CSV. Разделитель — ';' (Excel-совместимо для RU-локали), кодировка UTF-8
// с BOM, чтобы Excel корректно открыл кириллицу.
// Одна строка файла = один подход: Дата;Упражнение;Подход;Вес(кг);Повторы
// ---------------------------------------------------------------------------
static QString csvEscape(QString s)
{
    if (s.contains(QLatin1Char(';')) || s.contains(QLatin1Char('"'))
        || s.contains(QLatin1Char('\n'))) {
        s.replace(QLatin1Char('"'), QStringLiteral("\"\""));
        s.prepend(QLatin1Char('"')).append(QLatin1Char('"'));
    }
    return s;
}

bool WorkoutStore::exportCsv(const QString &path, QString *errorOut) const
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorOut)
            *errorOut = QStringLiteral("Не удалось открыть файл: %1").arg(path);
        return false;
    }

    QTextStream ts(&f);
    ts << QChar(0xFEFF);            // UTF-8 BOM — Excel корректно откроет кириллицу
    ts << QStringLiteral("Дата;Упражнение;Подход;Вес(кг);Повторы") << '\n';

    for (const Workout &w : m_items) {
        int setNo = 0;
        for (const QString &set : w.sets) {
            ++setNo;
            // разбор "80x8"
            QString s = set.toLower();
            const int xpos = s.indexOf(QRegularExpression(QStringLiteral("[xх]")));
            QString weight = xpos > 0 ? s.left(xpos) : s;
            QString reps   = xpos > 0 ? s.mid(xpos + 1) : QString();
            weight.remove(QLatin1Char(' '));
            reps.remove(QLatin1Char(' '));

            ts << w.date.toString(QStringLiteral("yyyy-MM-dd")) << ';'
               << csvEscape(w.exercise) << ';'
               << setNo << ';'
               << csvEscape(weight) << ';'
               << csvEscape(reps) << '\n';
        }
        if (w.sets.isEmpty()) {
            ts << w.date.toString(QStringLiteral("yyyy-MM-dd")) << ';'
               << csvEscape(w.exercise) << ";0;;\n";
        }
    }
    ts.flush();
    return true;
}

bool WorkoutStore::importCsv(const QString &path, QString *errorOut)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (errorOut)
            *errorOut = QStringLiteral("Файл не найден: %1").arg(path);
        return false;
    }
    QTextStream ts(&f);
    QString first = ts.readLine();
    if (!first.isEmpty()) {
        if (first.at(0) == QChar(0xFEFF))
            first.remove(0, 1); // снять BOM
        processCsvLine(first, m_items);
    }
    while (!ts.atEnd())
        processCsvLine(ts.readLine(), m_items);

    emit modelChanged();
    return true;
}

// Разбор одной CSV-строки: Дата;Упражнение;Подход;Вес(кг);Повторы
void WorkoutStore::processCsvLine(const QString &lineRaw, QList<Workout> &into)
{
    const QString line = lineRaw.trimmed();
    if (line.isEmpty())
        return;
    if (line.startsWith(QStringLiteral("\u0414\u0430\u0442\u0430"))) // "Дата" — заголовок
        return;

    const QStringList cols = line.split(QLatin1Char(';'));
    if (cols.size() < 5)
        return;

    const QDate d = QDate::fromString(cols[0].trimmed(), QStringLiteral("yyyy-MM-dd"));
    const QString ex = cols[1].trimmed();
    const QString weight = cols[3].trimmed();
    const QString reps = cols[4].trimmed();
    if (!d.isValid() || ex.isEmpty())
        return;

    // Склеиваем подходы одной тренировки (дата+упражнение) в одну запись
    Workout *target = nullptr;
    for (Workout &w : into) {
        if (w.date == d && w.exercise == ex) { target = &w; break; }
    }
    if (!target) {
        into.append(Workout(d, ex, QList<QString>()));
        target = &into.last();
    }
    if (!weight.isEmpty())
        target->sets << QStringLiteral("%1x%2").arg(weight, reps);
}
