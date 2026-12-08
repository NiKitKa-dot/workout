#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include "workoutdialog.h"

#include <QPropertyAnimation>
#include <QGraphicsOpacityEffect>
#include <QShowEvent>
#include <QTimer>
#include <QTableWidget>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QHeaderView>
#include <QSizePolicy>
#include <QBrush>
#include <QColor>
#include <QFileDialog>
#include <QMessageBox>
#include <QDesktopServices>
#include <QUrl>
#include <QFileInfo>
#include <QStandardPaths>
#include <QDir>
#include <QRegularExpression>

// ---------------------------------------------------------------------------
// Анимации реализованы встроенными механизмами Qt (без QTimer для плавности):
//  * QPropertyAnimation + QGraphicsOpacityEffect — плавное появление панели
//    кнопок при старте (easing-кривая InOutCubic).
//  * QVariantAnimation (в AnimatedHeader) — «бегущий» градиент шапки:
//    анимируемое значение не является свойством виджета.
//  * QTimer — только пошаговый эффект подсветки выбранной строки таблицы,
//    где плавность не критична (согласно рекомендациям).
// ---------------------------------------------------------------------------

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setupAdaptiveLayout();
    setupFadeInAnimation();

    connect(ui->tableWorkouts, &QTableWidget::cellClicked,
            this, &MainWindow::onTableClicked);

    // --- CRUD + CSV: связываем кнопки и модель данных -------------------
    connect(ui->btnAdd,      &QPushButton::clicked, this, &MainWindow::addWorkout);
    connect(ui->btnEdit,     &QPushButton::clicked, this, &MainWindow::editWorkout);
    connect(ui->btnDelete,   &QPushButton::clicked, this, &MainWindow::deleteWorkout);
    connect(ui->btnExportCsv,&QPushButton::clicked, this, &MainWindow::exportCsv);

    // Любое изменение в хранилище -> перерисовка таблицы
    connect(&m_store, &WorkoutStore::modelChanged, this, &MainWindow::refreshTable);

    // Загрузка сохранённых данных; если файла нет — демо-записи
    if (!m_store.load(m_store.defaultFilePath()) || m_store.count() == 0) {
        if (m_store.count() == 0) {
            m_store.add(Workout(QDate(2026, 11, 1), QStringLiteral("Жим лёжа"),
                                {QStringLiteral("80x8"), QStringLiteral("80x8"), QStringLiteral("80x8")}));
            m_store.add(Workout(QDate(2026, 11, 4), QStringLiteral("Приседания"),
                                {QStringLiteral("120x6"), QStringLiteral("120x6"), QStringLiteral("120x6"), QStringLiteral("120x6")}));
            m_store.add(Workout(QDate(2026, 11, 7), QStringLiteral("Тяга в наклоне"),
                                {QStringLiteral("70x10"), QStringLiteral("70x10"), QStringLiteral("70x10")}));
            saveStore();
        }
    }
    refreshTable();
}

MainWindow::~MainWindow()
{
    delete ui;
}

// ---------------------------------------------------------------------------
// Адаптивная компоновка: QSizePolicy + пружины addStretch() + отступы
// setContentsMargins()/setSpacing(). В .ui уже заданы базовые значения,
// здесь они уточняются программно и добавляется «мобильное» поведение.
// ---------------------------------------------------------------------------
void MainWindow::setupAdaptiveLayout()
{
    // 1. Отступы и расстояния главного layout (единый источник правды — код)
    QVBoxLayout *root = qobject_cast<QVBoxLayout *>(centralWidget()->layout());
    if (!root)
        return;
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    // 2. Таблица — главный растягиваемый виджет: тянется по обеим осям
    ui->tableWorkouts->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    ui->tableWorkouts->horizontalHeader()->setMinimumSectionSize(60);
    ui->tableWorkouts->horizontalHeader()->setStretchLastSection(true);

    // 3. Панель кнопок (QHBoxLayout из .ui): свои отступы/spacing и пружина.
    //    Если к моменту вызова кнопки ещё в QHBoxLayout (.ui), добавляем
    //    stretch-пружину в конец ряда. При последующем переносе в setupFadeInAnimation
    //    она сохранится внутри layout.
    for (int i = 0; i < root->count(); ++i) {
        QHBoxLayout *btnRow = qobject_cast<QHBoxLayout *>(root->itemAt(i)->layout());
        if (btnRow) {
            btnRow->setContentsMargins(0, 0, 0, 0);
            btnRow->setSpacing(8);
            btnRow->addStretch(1); // пружина: свободное место — после кнопок
            break;
        }
    }

    // 4. Кнопки: Preferred по горизонтали (не растягиваются), Minimum — чтобы
    //    текст не обрезался на узких экранах; фиксированная комфортная высота.
    const QList<QPushButton *> buttons = {
        ui->btnAdd, ui->btnEdit, ui->btnDelete, ui->btnExportCsv, ui->btnChart
    };
    for (QPushButton *b : buttons) {
        b->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        b->setMinimumHeight(34);
    }
}

void MainWindow::setButtonsOpacity(qreal v)
{
    m_buttonsOpacity = v;
    if (m_fadeEffect)
        m_fadeEffect->setOpacity(v);
}

void MainWindow::setupFadeInAnimation()
{
    // Панель кнопок — это QHBoxLayout; оборачиваем её в контейнер-виджет,
    // чтобы повесить QGraphicsOpacityEffect на реальный QWidget.
    QWidget *buttonBar = new QWidget(centralWidget());
    QHBoxLayout *oldLayout = nullptr;

    // Забираем layout кнопок из centralwidget и переносим в buttonBar
    for (int i = centralWidget()->layout()->count() - 1; i >= 0; --i) {
        QLayoutItem *item = centralWidget()->layout()->itemAt(i);
        QLayout *l = item->layout();
        if (l && qobject_cast<QHBoxLayout *>(l)) {
            oldLayout = static_cast<QHBoxLayout *>(l);
            centralWidget()->layout()->takeAt(i);
            break;
        }
    }
    if (!oldLayout)
        return;

    buttonBar->setLayout(oldLayout);
    centralWidget()->layout()->addWidget(buttonBar);

    m_fadeEffect = new QGraphicsOpacityEffect(buttonBar);
    buttonBar->setGraphicsEffect(m_fadeEffect);
    setButtonsOpacity(0.0);

    // Плавное появление: QPropertyAnimation по нашему Q_PROPERTY
    m_fadeAnim = new QPropertyAnimation(this, "buttonsOpacity", this);
    m_fadeAnim->setDuration(600);
    m_fadeAnim->setStartValue(0.0);
    m_fadeAnim->setEndValue(1.0);
    m_fadeAnim->setEasingCurve(QEasingCurve::InOutCubic);
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    // Запуск появления панели кнопок при первом показе окна
    if (m_fadeAnim && m_fadeAnim->state() != QPropertyAnimation::Running)
        m_fadeAnim->start(QAbstractAnimation::DeleteWhenStopped);
}

void MainWindow::onTableClicked()
{
    pulseRow(ui->tableWorkouts->currentRow());
}

void MainWindow::pulseRow(int row)
{
    if (row < 0)
        return;

    // Пошаговая подсветка: вспышка -> обычный фон за 2 шага. Здесь уместен
    // QTimer, т.к. это редкое дискретное событие без требований к плавности.
    if (!m_pulseTimer) {
        m_pulseTimer = new QTimer(this);
        m_pulseTimer->setInterval(150);
        connect(m_pulseTimer, &QTimer::timeout, this, [this]() {
            QTableWidget *t = ui->tableWorkouts;
            if (m_pulsedRow < 0 || m_pulsedRow >= t->rowCount()) {
                m_pulseTimer->stop();
                return;
            }
            const int cols = t->columnCount();
            QColor color;
            switch (m_pulseStep) {
            case 0:  color = QColor(255, 235, 59); break; // жёлтая вспышка
            default: color = QColor(Qt::transparent); m_pulseTimer->stop(); break;
            }
            for (int c = 0; c < cols; ++c) {
                QTableWidgetItem *it = t->item(m_pulsedRow, c);
                if (!it) continue;
                if (color == QColor(Qt::transparent))
                    it->setBackground(QBrush());
                else
                    it->setBackground(color);
            }
            ++m_pulseStep;
        });
    }

    // сброс предыдущей подсвеченной строки
    if (m_pulsedRow >= 0 && m_pulsedRow != row) {
        for (int c = 0; c < ui->tableWorkouts->columnCount(); ++c)
            if (QTableWidgetItem *it = ui->tableWorkouts->item(m_pulsedRow, c))
                it->setBackground(QBrush());
    }

    m_pulsedRow = row;
    m_pulseStep = 0;
    m_pulseTimer->start();
}

// ===========================================================================
// CRUD + CSV
// ===========================================================================

int MainWindow::selectedRow() const
{
    const int r = ui->tableWorkouts->currentRow();
    return (r >= 0 && r < m_store.count()) ? r : -1;
}

bool MainWindow::saveStore()
{
    return m_store.save(m_store.defaultFilePath());
}

// Краткое описание подходов для колонки «Подходы»: "4x6" = 4 подхода по 6 повт.
static QString setsSummary(const Workout &w)
{
    if (w.sets.isEmpty())
        return QStringLiteral("-");
    static const QRegularExpression re(QStringLiteral("[xх]"));
    QString reps;
    bool same = true;
    for (const QString &s : w.sets) {
        const QStringList parts = s.split(re);
        const QString r = parts.size() > 1 ? parts.last().trimmed() : QString();
        if (reps.isNull())
            reps = r;
        else if (reps != r)
            same = false;
    }
    return same ? QStringLiteral("%1x%2").arg(w.sets.size()).arg(reps)
                : QString::number(w.sets.size());
}

void MainWindow::refreshTable()
{
    QTableWidget *t = ui->tableWorkouts;
    t->setRowCount(0);

    for (const Workout &w : m_store.items()) {
        const int r = t->rowCount();
        t->insertRow(r);
        t->setItem(r, 0, new QTableWidgetItem(
                         w.date.toString(QStringLiteral("dd.MM.yyyy"))));
        t->setItem(r, 1, new QTableWidgetItem(w.exercise));
        t->setItem(r, 2, new QTableWidgetItem(setsSummary(w)));
        t->setItem(r, 3, new QTableWidgetItem(
                         w.maxWeightKg() > 0
                             ? QStringLiteral("%1 кг").arg(w.maxWeightKg())
                             : QStringLiteral("-")));
        // строка только для чтения
        for (int c = 0; c < t->columnCount(); ++c)
            if (QTableWidgetItem *it = t->item(r, c))
                it->setFlags(it->flags() & ~Qt::ItemIsEditable);
    }

    statusBar()->showMessage(tr("Записей: %1").arg(m_store.count()));
}

void MainWindow::addWorkout()
{
    WorkoutDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted) {
        m_store.add(dlg.workout());
        saveStore();
        // выделить новую строку
        ui->tableWorkouts->setCurrentCell(m_store.count() - 1, 0);
        statusBar()->showMessage(tr("Тренировка добавлена"), 3000);
    }
}

void MainWindow::editWorkout()
{
    const int row = selectedRow();
    if (row < 0) {
        QMessageBox::information(this, tr("Редактирование"),
                                 tr("Сначала выберите запись в таблице."));
        return;
    }
    WorkoutDialog dlg(this);
    dlg.setWindowTitle(tr("Редактирование тренировки"));
    dlg.setWorkout(m_store.at(row));
    if (dlg.exec() == QDialog::Accepted) {
        m_store.update(row, dlg.workout());
        saveStore();
        statusBar()->showMessage(tr("Запись обновлена"), 3000);
    }
}

void MainWindow::deleteWorkout()
{
    const int row = selectedRow();
    if (row < 0) {
        QMessageBox::information(this, tr("Удаление"),
                                 tr("Сначала выберите запись в таблице."));
        return;
    }
    const Workout &w = m_store.at(row);
    const auto answer = QMessageBox::question(
        this, tr("Удаление"),
        tr("Удалить тренировку «%1» от %2?")
            .arg(w.exercise, w.date.toString(QStringLiteral("dd.MM.yyyy"))));
    if (answer == QMessageBox::Yes) {
        m_store.removeAt(row);
        saveStore();
        statusBar()->showMessage(tr("Запись удалена"), 3000);
    }
}

void MainWindow::exportCsv()
{
    if (m_store.count() == 0) {
        QMessageBox::information(this, tr("Экспорт CSV"),
                                 tr("Нет данных для экспорта."));
        return;
    }

    const QString suggested =
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
        + QStringLiteral("/workouts.csv");

    const QString path = QFileDialog::getSaveFileName(
        this, tr("Экспорт в CSV"), suggested,
        tr("CSV-файлы (*.csv);;Все файлы (*)"));
    if (path.isEmpty())
        return;   // пользователь отменил

    QString err;
    if (!m_store.exportCsv(path, &err)) {
        QMessageBox::critical(this, tr("Ошибка экспорта"), err);
        return;
    }
    const int rows = m_store.count();
    statusBar()->showMessage(tr("CSV сохранён: %1").arg(path), 5000);
    QMessageBox::information(this, tr("Экспорт CSV"),
                             tr("Экспортировано тренировок: %1.\nФайл: %2")
                                 .arg(rows).arg(QDir::toNativeSeparators(path)));
}
