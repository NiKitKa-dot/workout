#include "workout.h"

#include <QStringList>
#include <QLocale>
#include <QRegularExpression>

// Разбор строки подхода вида "80x8", "80 x 8", "80кг x8" -> вес (double).
static double parseSetWeight(const QString &set)
{
    // Берём число до символа 'x'/'х' (латиница/кириллица)
    QString s = set.toLower();
    const int xpos = s.indexOf(QRegularExpression(QStringLiteral("[xх]")));
    if (xpos <= 0)
        return -1.0;
    QString weightPart = s.left(xpos);
    // Оставляем только цифры и разделитель-точку/запятую
    QString num;
    for (const QChar &c : weightPart) {
        if (c.isDigit() || c == QLatin1Char('.') || c == QLatin1Char(','))
            num += c;
    }
    if (num.isEmpty())
        return -1.0;
    bool ok = false;
    double w = QLocale::c().toDouble(num, &ok);
    return ok ? w : -1.0;
}

double Workout::maxWeightKg() const
{
    double best = 0.0;
    for (const QString &s : sets)
        best = qMax(best, parseSetWeight(s));
    return best;
}

QString Workout::setsToString() const
{
    QStringList parts;
    for (const QString &s : sets) {
        QString t = s;
        t.remove(QLatin1Char(' '));
        parts << t;
    }
    return parts.join(QStringLiteral(", "));
}
