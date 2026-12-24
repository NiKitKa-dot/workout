#include "workoutdialog.h"
#include <QRegularExpression>
#include <QDateEdit>
#include <QLineEdit>
#include <QTextEdit>
#include <QLabel>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QMessageBox>

WorkoutDialog::WorkoutDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Тренировка"));

    m_date = new QDateEdit(QDate::currentDate(), this);
    m_date->setCalendarPopup(true);                 // удобно на тач-устройствах
    m_date->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));

    m_exercise = new QLineEdit(this);
    m_exercise->setPlaceholderText(tr("Например: Жим лёжа"));

    m_sets = new QTextEdit(this);
    m_sets->setPlaceholderText(tr("Подходы, каждый с новой строки:\n80x8\n85x6\n90x5"));
    m_sets->setAcceptRichText(false);
    m_sets->setMinimumHeight(120);

    QFormLayout *form = new QFormLayout;
    form->addRow(tr("Дата:"), m_date);
    form->addRow(tr("Упражнение:"), m_exercise);
    form->addRow(tr("Подходы (вес x повторы):"), m_sets);

    QPushButton *ok = new QPushButton(tr("Сохранить"), this);
    ok->setDefault(true);
    QDialogButtonBox *box = new QDialogButtonBox(Qt::Horizontal, this);
    box->addButton(ok, QDialogButtonBox::AcceptRole);
    box->addButton(new QPushButton(tr("Отмена")), QDialogButtonBox::RejectRole);
    connect(box, &QDialogButtonBox::accepted, this, &WorkoutDialog::validateAndAccept);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);   // адаптивные отступы
    root->setSpacing(10);
    root->addLayout(form);
    root->addWidget(box);

    // Адаптивность: диалог тянется, поля — по ширине
    m_exercise->setMinimumWidth(200);
}

void WorkoutDialog::setWorkout(const Workout &w)
{
    if (w.date.isValid())
        m_date->setDate(w.date);
    m_exercise->setText(w.exercise);
    m_sets->setPlainText(w.sets.join(QLatin1Char('\n')));
}

void WorkoutDialog::validateAndAccept()
{
    const QString exercise = m_exercise->text().trimmed();
    if (exercise.isEmpty()) {
        QMessageBox::warning(this, tr("Ошибка ввода"),
                             tr("Введите название упражнения."));
        m_exercise->setFocus();
        return;
    }

    const QStringList rawLines = m_sets->toPlainText().split('\n', Qt::SkipEmptyParts);
    QStringList validSets;
    // Формат: весxповторы (допускается точка/запятая в весе и латинская 'x' или кириллическая 'х')
    static const QRegularExpression setRe(QStringLiteral("^\\s*\\d+([.,]\\d+)?\\s*[xх]\\s*\\d+\\s*$"),
                                          QRegularExpression::CaseInsensitiveOption);

    for (const QString &line : rawLines) {
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty())
            continue;
        if (!setRe.match(trimmed).hasMatch()) {
            QMessageBox::warning(
                this, tr("Некорректный формат подхода"),
                tr("Строка «%1» не соответствует формату «весxповторы».\n"
                   "Пример: 80x8 или 82.5x6").arg(trimmed));
            m_sets->setFocus();
            return;
        }
        validSets.append(trimmed);
    }

    if (validSets.isEmpty()) {
        QMessageBox::warning(this, tr("Ошибка ввода"),
                             tr("Добавьте хотя бы один подход в формате «весxповторы» (например, 80x8)."));
        m_sets->setFocus();
        return;
    }

    accept();
}


Workout WorkoutDialog::workout() const
{
    Workout w;
    w.date = m_date->date();
    w.exercise = m_exercise->text().trimmed();

    const QStringList lines =
        m_sets->toPlainText().split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString t = line.trimmed();
        if (!t.isEmpty())
            w.sets << t;
    }
    return w;
}
