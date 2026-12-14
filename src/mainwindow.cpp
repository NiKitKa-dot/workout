#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include "workoutdialog.h"
#include "progresschartwidget.h"
#include "toastnotification.h"
#include <QPainter>
#include <QApplication>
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
#include <QDialog>
#include <QComboBox>
#include <QSet>
#include <QPixmap>

static QIcon makeButtonIcon(const QString &type, const QColor &color)
{
    QPixmap pix(20, 20);
    pix.fill(Qt::transparent);

    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));

    if (type == "add") {
        p.drawLine(10, 4, 10, 16);
        p.drawLine(4, 10, 16, 10);
    } else if (type == "edit") {
        p.drawLine(4, 16, 15, 5);
        p.drawLine(13, 4, 16, 7);
        p.drawLine(3, 17, 7, 16);
    } else if (type == "delete") {
        p.drawLine(4, 6, 16, 6);
        p.drawRect(6, 6, 8, 10);
        p.drawLine(8, 3, 12, 3);
    } else if (type == "csv") {
        p.drawLine(10, 3, 10, 13);
        p.drawLine(6, 9, 10, 13);
        p.drawLine(14, 9, 10, 13);
        p.drawLine(4, 16, 16, 16);
    } else if (type == "chart") {
        p.drawLine(3, 15, 8, 10);
        p.drawLine(8, 10, 12, 13);
        p.drawLine(12, 13, 17, 5);
    }
    return QIcon(pix);
}



MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setupAdaptiveLayout();
    setupFadeInAnimation();

    m_toast = new ToastNotification(this);


    ui->btnAdd->setIcon(makeButtonIcon("add", Qt::white));
    ui->btnEdit->setIcon(makeButtonIcon("edit", QColor(33, 150, 243)));
    ui->btnDelete->setIcon(makeButtonIcon("delete", QColor(229, 57, 53)));
    ui->btnExportCsv->setIcon(makeButtonIcon("csv", QColor(33, 150, 243)));
    ui->btnChart->setIcon(makeButtonIcon("chart", QColor(0, 200, 83)));



    // Настройка внешнего вида таблицы
    ui->tableWorkouts->setAlternatingRowColors(true);
    ui->tableWorkouts->verticalHeader()->setVisible(false);

    // Выпадающий список выбора темы
    m_themeCombo = new QComboBox(this);
    m_themeCombo->setMinimumHeight(34);
    m_themeCombo->addItem(tr("☀️ Светлая"), LightTheme);
    m_themeCombo->addItem(tr("🌙 Тёмная"), DarkTheme);
    m_themeCombo->addItem(tr("💪 Мужская"), MaleTheme);
    m_themeCombo->addItem(tr("🌸 Женская"), FemaleTheme);

    if (QLayout *btnLayout = ui->btnAdd->parentWidget()->layout()) {
        btnLayout->addWidget(m_themeCombo);
    }
    connect(m_themeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onThemeChanged);

    // Применяем светлую тему по умолчанию
    applyTheme(LightTheme);

    connect(ui->tableWorkouts, &QTableWidget::cellClicked,
            this, &MainWindow::onTableClicked);

    // --- CRUD + CSV: связываем кнопки и модель данных -------------------
    connect(ui->btnAdd,       &QPushButton::clicked, this, &MainWindow::addWorkout);
    connect(ui->btnEdit,      &QPushButton::clicked, this, &MainWindow::editWorkout);
    connect(ui->btnDelete,    &QPushButton::clicked, this, &MainWindow::deleteWorkout);
    connect(ui->btnExportCsv, &QPushButton::clicked, this, &MainWindow::exportCsv);

    // Кнопка графика прогресса
    connect(ui->btnChart, &QPushButton::clicked, this, [this]() {
        QDialog dlg(this);
        dlg.setWindowTitle(tr("График прогресса"));
        dlg.resize(680, 420);

        QVBoxLayout *lay = new QVBoxLayout(&dlg);
        QComboBox *combo = new QComboBox(&dlg);
        combo->addItem(tr("Все упражнения"), QString());

        QSet<QString> uniqueEx;
        for (const Workout &w : m_store.items())
            uniqueEx.insert(w.exercise);
        for (const QString &ex : uniqueEx)
            combo->addItem(ex, ex);

        ProgressChartWidget *chart = new ProgressChartWidget(&dlg);
        chart->setDarkTheme(isDarkPalette());
        chart->setData(m_store.items());

        connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&]() {
            chart->setData(m_store.items(), combo->currentData().toString());
        });

        lay->addWidget(combo);
        lay->addWidget(chart, 1);
        dlg.exec();
    });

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

void MainWindow::setupAdaptiveLayout()
{
    QVBoxLayout *root = qobject_cast<QVBoxLayout *>(centralWidget()->layout());
    if (!root)
        return;
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    ui->tableWorkouts->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    ui->tableWorkouts->horizontalHeader()->setMinimumSectionSize(60);
    ui->tableWorkouts->horizontalHeader()->setStretchLastSection(true);

    for (int i = 0; i < root->count(); ++i) {
        QHBoxLayout *btnRow = qobject_cast<QHBoxLayout *>(root->itemAt(i)->layout());
        if (btnRow) {
            btnRow->setContentsMargins(0, 0, 0, 0);
            btnRow->setSpacing(8);
            btnRow->addStretch(1);
            break;
        }
    }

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
    QWidget *buttonBar = new QWidget(centralWidget());
    QHBoxLayout *oldLayout = nullptr;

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

    m_fadeAnim = new QPropertyAnimation(this, "buttonsOpacity", this);
    m_fadeAnim->setDuration(600);
    m_fadeAnim->setStartValue(0.0);
    m_fadeAnim->setEndValue(1.0);
    m_fadeAnim->setEasingCurve(QEasingCurve::InOutCubic);
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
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
            case 0:  color = QColor(255, 235, 59); break;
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

    if (m_pulsedRow >= 0 && m_pulsedRow != row) {
        for (int c = 0; c < ui->tableWorkouts->columnCount(); ++c)
            if (QTableWidgetItem *it = ui->tableWorkouts->item(m_pulsedRow, c))
                it->setBackground(QBrush());
    }

    m_pulsedRow = row;
    m_pulseStep = 0;
    m_pulseTimer->start();
}

int MainWindow::selectedRow() const
{
    const int r = ui->tableWorkouts->currentRow();
    return (r >= 0 && r < m_store.count()) ? r : -1;
}

bool MainWindow::saveStore()
{
    return m_store.save(m_store.defaultFilePath());
}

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
        ui->tableWorkouts->setCurrentCell(m_store.count() - 1, 0);
        if (m_toast)
            m_toast->showMessage(tr("Тренировка добавлена!"));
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
        if (m_toast)
            m_toast->showMessage(tr("Запись обновлена"));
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
        if (m_toast)
            m_toast->showMessage(tr("Запись удалена"), true);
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
        return;

    QString err;
    if (!m_store.exportCsv(path, &err)) {
        QMessageBox::critical(this, tr("Ошибка экспорта"), err);
        return;
    }
    const int rows = m_store.count();
    if (m_toast)
        m_toast->showMessage(tr("CSV успешно сохранён"));
    QMessageBox::information(this, tr("Экспорт CSV"),
                             tr("Экспортировано тренировок: %1.\nФайл: %2")
                                 .arg(rows).arg(QDir::toNativeSeparators(path)));
}

bool MainWindow::isDarkPalette() const
{
    return m_currentTheme == DarkTheme || m_currentTheme == MaleTheme;
}

void MainWindow::onThemeChanged(int index)
{
    if (!m_themeCombo)
        return;
    Theme selected = static_cast<Theme>(m_themeCombo->itemData(index).toInt());
    applyTheme(selected);
    if (m_toast)
        m_toast->showMessage(tr("Тема: %1").arg(m_themeCombo->currentText()));
}

void MainWindow::applyTheme(Theme theme)
{
    m_currentTheme = theme;

    const QString lightQss = R"(
        QMainWindow, QDialog {
            background-color: #f4f6fa;
            color: #1e2430;
        }
        QTableWidget {
            background-color: #ffffff;
            alternate-background-color: #f8fafd;
            border: 1px solid #dfe4ed;
            border-radius: 10px;
            gridline-color: #edf1f7;
            selection-background-color: #e3f2fd;
            selection-color: #0d47a1;
            outline: 0;
        }
        QHeaderView::section {
            background-color: #f1f4f9;
            color: #4a5568;
            font-weight: bold;
            padding: 8px;
            border: none;
            border-bottom: 1px solid #dfe4ed;
        }
        QPushButton, QComboBox {
            background-color: #ffffff;
            color: #1e2430;
            border: 1px solid #d0d7e2;
            border-radius: 8px;
            padding: 6px 12px;
            font-weight: 500;
        }
        QPushButton:hover, QComboBox:hover {
            background-color: #eef4fc;
            border-color: #2196f3;
        }
        QPushButton#btnAdd {
            background-color: #2196f3;
            color: white;
            border: none;
        }
        QPushButton#btnAdd:hover {
            background-color: #1976d2;
        }
        QPushButton#btnDelete:hover {
            background-color: #ffebee;
            border-color: #e53935;
            color: #c62828;
        }
        QLineEdit, QDateEdit, QTextEdit {
            background-color: #ffffff;
            border: 1px solid #d0d7e2;
            border-radius: 8px;
            padding: 5px 8px;
        }
    )";

    const QString darkQss = R"(
        QMainWindow, QDialog {
            background-color: #16181d;
            color: #e2e8f0;
        }
        QLabel {
            color: #e2e8f0;
        }
        QTableWidget {
            background-color: #1e2026;
            alternate-background-color: #242730;
            border: 1px solid #2e3340;
            border-radius: 10px;
            gridline-color: #2a2e39;
            color: #e2e8f0;
            selection-background-color: #1e3a5f;
            selection-color: #90caf9;
            outline: 0;
        }
        QHeaderView::section {
            background-color: #252832;
            color: #a0aec0;
            font-weight: bold;
            padding: 8px;
            border: none;
            border-bottom: 1px solid #2e3340;
        }
        QPushButton, QComboBox {
            background-color: #252832;
            color: #e2e8f0;
            border: 1px solid #363b49;
            border-radius: 8px;
            padding: 6px 12px;
            font-weight: 500;
        }
        QPushButton:hover, QComboBox:hover {
            background-color: #2f3442;
            border-color: #2196f3;
        }
        QComboBox QAbstractItemView {
            background-color: #252832;
            color: #e2e8f0;
            selection-background-color: #1e3a5f;
        }
        QPushButton#btnAdd {
            background-color: #2196f3;
            color: white;
            border: none;
        }
        QPushButton#btnAdd:hover {
            background-color: #42a5f5;
        }
        QPushButton#btnDelete:hover {
            background-color: #3b1e22;
            border-color: #ef5350;
            color: #ef9a9a;
        }
        QLineEdit, QDateEdit, QTextEdit {
            background-color: #1e2026;
            color: #e2e8f0;
            border: 1px solid #363b49;
            border-radius: 8px;
            padding: 5px 8px;
        }
        QStatusBar {
            color: #94a3b8;
        }
    )";
    // Мужская тема: глубокий чёрный-зелёный
    // Мужская тема: чёрно-зелёная
    const QString maleQss = R"(
        QMainWindow, QDialog {
            background-color: #090d0b;
            color: #d9f2e4;
        }
        QLabel {
            color: #d9f2e4;
        }
        QTableWidget {
            background-color: #0e1411;
            alternate-background-color: #131c17;
            border: 1px solid #1e3a2b;
            border-radius: 10px;
            gridline-color: #172b20;
            color: #e6fff0;
            selection-background-color: #00a843;
            selection-color: #ffffff;
            outline: 0;
        }
        QHeaderView::section {
            background-color: #111a15;
            color: #4ade80;
            font-weight: bold;
            padding: 8px;
            border: none;
            border-bottom: 1px solid #1f422f;
        }
        QPushButton, QComboBox {
            background-color: #111a15;
            color: #d9f2e4;
            border: 1px solid #224733;
            border-radius: 8px;
            padding: 6px 12px;
            font-weight: 600;
        }
        QPushButton:hover, QComboBox:hover {
            background-color: #17291f;
            border-color: #00c853;
        }
        QComboBox QAbstractItemView {
            background-color: #111a15;
            color: #d9f2e4;
            selection-background-color: #00a843;
        }
        QPushButton#btnAdd {
            background-color: #00a843;
            color: #ffffff;
            border: 1px solid #00e676;
        }
        QPushButton#btnAdd:hover {
            background-color: #00c853;
        }
        QPushButton#btnDelete:hover {
            background-color: #2b1216;
            border-color: #ff1744;
            color: #ff8a80;
        }
        QLineEdit, QDateEdit, QTextEdit {
            background-color: #0e1411;
            color: #d9f2e4;
            border: 1px solid #224733;
            border-radius: 8px;
            padding: 5px 8px;
        }
        QStatusBar {
            color: #4ade80;
        }
    )";


    // Женская тема: нежно розово-белая
    const QString femaleQss = R"(
        QMainWindow, QDialog {
            background-color: #fff6f9;
            color: #4a2535;
        }
        QLabel {
            color: #4a2535;
        }
        QTableWidget {
            background-color: #ffffff;
            alternate-background-color: #fff0f5;
            border: 1px solid #f8bbd0;
            border-radius: 10px;
            gridline-color: #fce4ec;
            color: #4a2535;
            selection-background-color: #f8bbd0;
            selection-color: #880e4f;
            outline: 0;
        }
        QHeaderView::section {
            background-color: #fce4ec;
            color: #ad1457;
            font-weight: bold;
            padding: 8px;
            border: none;
            border-bottom: 1px solid #f48fb1;
        }
        QPushButton, QComboBox {
            background-color: #ffffff;
            color: #5c2b40;
            border: 1px solid #f48fb1;
            border-radius: 8px;
            padding: 6px 12px;
            font-weight: 500;
        }
        QPushButton:hover, QComboBox:hover {
            background-color: #fce4ec;
            border-color: #ec407a;
        }
        QComboBox QAbstractItemView {
            background-color: #ffffff;
            color: #5c2b40;
            selection-background-color: #f8bbd0;
            selection-color: #880e4f;
        }
        QPushButton#btnAdd {
            background-color: #ec407a;
            color: #ffffff;
            border: none;
        }
        QPushButton#btnAdd:hover {
            background-color: #d81b60;
        }
        QPushButton#btnDelete:hover {
            background-color: #ffebee;
            border-color: #e53935;
            color: #c62828;
        }
        QLineEdit, QDateEdit, QTextEdit {
            background-color: #ffffff;
            color: #4a2535;
            border: 1px solid #f48fb1;
            border-radius: 8px;
            padding: 5px 8px;
        }
        QStatusBar {
            color: #ad1457;
        }
    )";

    switch (theme) {
    case DarkTheme:
        qApp->setStyleSheet(darkQss);
        break;
    case MaleTheme:
        qApp->setStyleSheet(maleQss);
        break;
    case FemaleTheme:
        qApp->setStyleSheet(femaleQss);
        break;
    case LightTheme:
    default:
        qApp->setStyleSheet(lightQss);
        break;
    }
}
