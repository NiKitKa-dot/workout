#include "mainwindow.h"
#include "./ui_mainwindow.h"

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

    // Демонстрационные данные, чтобы анимацию выбора можно было увидеть сразу
    const QList<QStringList> demo = {
        {"01.11.2026", "Жим лёжа",        "3x8",  "80 кг"},
        {"04.11.2026", "Приседания",      "4x6",  "120 кг"},
        {"07.11.2026", "Тяга в наклоне",  "3x10", "70 кг"},
    };
    for (const QStringList &row : demo) {
        const int r = ui->tableWorkouts->rowCount();
        ui->tableWorkouts->insertRow(r);
        for (int c = 0; c < row.size(); ++c)
            ui->tableWorkouts->setItem(r, c, new QTableWidgetItem(row[c]));
    }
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
        if (qobject_cast<QHBoxLayout *>(item->layout())) {
            oldLayout = item->layout();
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
