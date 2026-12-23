#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include "workoutdialog.h"
#include "progresschartwidget.h"
#include "toastnotification.h"

#include <QApplication>
#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QDate>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPainter>
#include <QPixmap>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QShortcut>
#include <QShowEvent>
#include <QSizePolicy>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTimer>
#include <QToolBar>
#include <QUrl>
#include <QVBoxLayout>
#include <QtConcurrent>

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

// Позволяет сортировать даты и числа (вес, подходы) по значению, а не как текст
class SortableTableItem : public QTableWidgetItem
{
public:
    SortableTableItem(const QString &text, const QVariant &sortKey)
        : QTableWidgetItem(text)
    {
        setData(Qt::UserRole, sortKey);
    }

    bool operator<(const QTableWidgetItem &other) const override
    {
        const QVariant a = data(Qt::UserRole);
        const QVariant b = other.data(Qt::UserRole);
        if (a.isValid() && b.isValid() && a.typeId() == b.typeId()) {
            if (a.typeId() == QMetaType::QDate)
                return a.toDate() < b.toDate();
            if (a.typeId() == QMetaType::Double)
                return a.toDouble() < b.toDouble();
            if (a.typeId() == QMetaType::Int)
                return a.toInt() < b.toInt();
        }
        return QTableWidgetItem::operator<(other);
    }
};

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

    // Настройка внешнего вида и ровных пропорций колонок таблицы
    ui->tableWorkouts->setAlternatingRowColors(true);
    ui->tableWorkouts->verticalHeader()->setVisible(false);

    QHeaderView *hh = ui->tableWorkouts->horizontalHeader();
    hh->setStretchLastSection(false);
    hh->setSectionResizeMode(0, QHeaderView::ResizeToContents); // Дата
    hh->setSectionResizeMode(1, QHeaderView::Stretch);          // Упражнения — тянется
    hh->setSectionResizeMode(2, QHeaderView::ResizeToContents); // Подходы
    hh->setSectionResizeMode(3, QHeaderView::ResizeToContents); // Вес

    // Включаем сортировку по клику на заголовок столбца
    ui->tableWorkouts->setSortingEnabled(true);
    ui->tableWorkouts->horizontalHeader()->setSortIndicatorShown(true);

    // Выпадающий список выбора темы
    m_themeCombo = new QComboBox(this);
    m_themeCombo->setMinimumHeight(34);
    m_themeCombo->setMinimumWidth(145);
    m_themeCombo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_themeCombo->addItem(tr("☀️ Светлая"), LightTheme);
    m_themeCombo->addItem(tr("🌙 Тёмная"), DarkTheme);
    m_themeCombo->addItem(tr("💪 Мужская"), MaleTheme);
    m_themeCombo->addItem(tr("🌸 Женская"), FemaleTheme);

    if (QLayout *btnLayout = ui->btnAdd->parentWidget()->layout()) {
        btnLayout->addWidget(m_themeCombo);
    }
    connect(m_themeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onThemeChanged);

    // Загружаем сохранённые настройки (геометрия окна и тема)
    QSettings settings("WorkoutDiary", "WorkoutApp");
    restoreGeometry(settings.value("window/geometry").toByteArray());
    int savedTheme = settings.value("ui/theme", LightTheme).toInt();
    m_themeCombo->setCurrentIndex(savedTheme);
    applyTheme(static_cast<Theme>(savedTheme));

    // Панель над таблицей: Поиск + фильтр по упражнению + фильтр по дате + Сброс + Вайб
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(tr("Поиск (Ctrl+F)..."));
    m_searchEdit->setMinimumHeight(34);

    m_exerciseFilter = new QComboBox(this);
    m_exerciseFilter->setMinimumHeight(34);
    m_exerciseFilter->setMinimumWidth(140);
    m_exerciseFilter->addItem(tr("Все упражнения"), QString());

    m_dateFilter = new QComboBox(this);
    m_dateFilter->setMinimumHeight(34);
    m_dateFilter->addItem(tr("Все даты"), 0);
    m_dateFilter->addItem(tr("Сегодня"), 1);
    m_dateFilter->addItem(tr("За 7 дней"), 7);
    m_dateFilter->addItem(tr("За 30 дней"), 30);

    QPushButton *btnReset = new QPushButton(tr("Сброс"), this);
    btnReset->setMinimumHeight(34);

    QPushButton *btnVibe = new QPushButton(tr("🎲 Узнать тренировочный вайб"), this);
    btnVibe->setObjectName("btnVibe");
    btnVibe->setMinimumHeight(34);
    connect(btnVibe, &QPushButton::clicked, this, &MainWindow::showWorkoutVibe);

    QHBoxLayout *topBar = new QHBoxLayout;
    topBar->setContentsMargins(0, 0, 0, 0);
    topBar->setSpacing(8);
    topBar->addWidget(m_searchEdit, 1);
    topBar->addWidget(m_exerciseFilter);
    topBar->addWidget(m_dateFilter);
    topBar->addWidget(btnReset);
    topBar->addWidget(btnVibe);

    if (QVBoxLayout *root = qobject_cast<QVBoxLayout *>(centralWidget()->layout())) {
        root->insertLayout(1, topBar);
    }

    connect(m_searchEdit, &QLineEdit::textChanged, this, &MainWindow::applyFilters);
    connect(m_exerciseFilter, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::applyFilters);
    connect(m_dateFilter, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::applyFilters);
    connect(btnReset, &QPushButton::clicked, this, [this]() {
        m_searchEdit->clear();
        m_exerciseFilter->setCurrentIndex(0);
        m_dateFilter->setCurrentIndex(0);
        applyFilters();
    });

    // Горячая клавиша для поиска (остальные N, D, S заданы в меню QMenu!)
    auto *shortcutF = new QShortcut(QKeySequence("Ctrl+F"), this);
    shortcutF->setContext(Qt::ApplicationShortcut);
    connect(shortcutF, &QShortcut::activated, m_searchEdit, [this]() {
        m_searchEdit->setFocus();
        m_searchEdit->selectAll();
    });

    // Главное меню (QMenuBar)
    QMenu *fileMenu = menuBar()->addMenu(tr("Файл"));
    fileMenu->addAction(tr("Экспорт CSV"), QKeySequence("Ctrl+S"), this, &MainWindow::exportCsv);
    fileMenu->addAction(tr("Импорт CSV (в фоне)"), this, [this]() {
        QString path = QFileDialog::getOpenFileName(this, tr("Импорт CSV"), QString(), "CSV (*.csv)");
        if (path.isEmpty())
            return;

        QProgressBar *bar = new QProgressBar(this);
        bar->setRange(0, 0);
        statusBar()->addPermanentWidget(bar);

        auto *watcher = new QFutureWatcher<bool>(this);
        connect(watcher, &QFutureWatcher<bool>::finished, this, [this, watcher, bar]() {
            bool ok = watcher->result();
            statusBar()->removeWidget(bar);
            bar->deleteLater();
            watcher->deleteLater();
            if (ok) {
                saveStore();
                if (m_toast)
                    m_toast->showMessage(tr("CSV импортирован"));
            } else {
                QMessageBox::warning(this, tr("Ошибка"), tr("Не удалось импортировать файл."));
            }
        });
        watcher->setFuture(QtConcurrent::run([this, path]() {
            return m_store.importCsv(path);
        }));
    });
    fileMenu->addSeparator();
    fileMenu->addAction(tr("Выход"), this, &QWidget::close);

    QMenu *editMenu = menuBar()->addMenu(tr("Правка"));
    editMenu->addAction(tr("Добавить тренировку"), QKeySequence("Ctrl+N"), this, &MainWindow::addWorkout);
    editMenu->addAction(tr("Редактировать"), this, &MainWindow::editWorkout);
    editMenu->addAction(tr("Удалить"), QKeySequence("Ctrl+D"), this, &MainWindow::deleteWorkout);

    QMenu *toolsMenu = menuBar()->addMenu(tr("Инструменты"));
    toolsMenu->addAction(tr("Погода для тренировки (API)"), this, [this]() {
        auto *nam = new QNetworkAccessManager(this);
        QUrl url("https://api.open-meteo.com/v1/forecast?latitude=55.75&longitude=37.62&current_weather=true");
        QNetworkReply *reply = nam->get(QNetworkRequest(url));
        connect(reply, &QNetworkReply::finished, this, [this, reply, nam]() {
            if (reply->error() == QNetworkReply::NoError) {
                QJsonObject root = QJsonDocument::fromJson(reply->readAll()).object();
                QJsonObject weather = root.value("current_weather").toObject();
                double temp = weather.value("temperature").toDouble();
                double wind = weather.value("windspeed").toDouble();
                QMessageBox msg(this);
                msg.setWindowTitle(tr("Погода сейчас"));
                msg.setText(tr("Температура: %1 °C\nВетер: %2 км/ч").arg(temp).arg(wind));
                msg.setIcon(QMessageBox::Information);
                msg.setStandardButtons(QMessageBox::Ok);
                msg.setMinimumWidth(300);
                msg.exec();
            } else {
                QMessageBox::warning(this, tr("Ошибка сети"), reply->errorString());
            }
            reply->deleteLater();
            nam->deleteLater();
        });
    });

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
    // Инициализируем базу данных SQLite (workouts.db)
    const bool dbOk = m_store.initSqlite();
    if (dbOk) {
        m_store.loadFromSqlite();
    }

    // Если БД пуста — пробуем мигрировать из старого JSON, иначе создаём демо-записи
    if (m_store.count() == 0) {
        m_store.load(m_store.defaultFilePath());
    }
    if (m_store.count() == 0) {
        m_store.add(Workout(QDate(2026, 11, 1), QStringLiteral("Жим лёжа"),
                            {QStringLiteral("80x8"), QStringLiteral("80x8"), QStringLiteral("80x8")}));
        m_store.add(Workout(QDate(2026, 11, 4), QStringLiteral("Приседания"),
                            {QStringLiteral("120x6"), QStringLiteral("120x6"), QStringLiteral("120x6"), QStringLiteral("120x6")}));
        m_store.add(Workout(QDate(2026, 11, 7), QStringLiteral("Тяга в наклоне"),
                            {QStringLiteral("70x10"), QStringLiteral("70x10"), QStringLiteral("70x10")}));
        saveStore();
    }

    refreshTable();
}

MainWindow::~MainWindow()
{
    QSettings settings("WorkoutDiary", "WorkoutApp");
    settings.setValue("window/geometry", saveGeometry());
    settings.setValue("ui/theme", static_cast<int>(m_currentTheme));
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
                if (!it)
                    continue;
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
    if (r < 0)
        return -1;
    QTableWidgetItem *item = ui->tableWorkouts->item(r, 0);
    if (!item)
        return -1;
    const QVariant idxVar = item->data(Qt::UserRole + 1);
    const int idx = idxVar.isValid() ? idxVar.toInt() : r;
    return (idx >= 0 && idx < m_store.count()) ? idx : -1;
}


bool MainWindow::saveStore()
{
    const bool okDb = m_store.saveToSqlite();
    const bool okJson = m_store.save(m_store.defaultFilePath()); // резервная копия JSON
    return okDb || okJson;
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
    const bool wasSorting = t->isSortingEnabled();
    t->setSortingEnabled(false);
    t->setRowCount(0);

    for (int i = 0; i < m_store.count(); ++i) {
        const Workout &w = m_store.at(i);
        const int r = t->rowCount();
        t->insertRow(r);

        // 0: Дата (сортируется как QDate)
        auto *dateItem = new SortableTableItem(
            w.date.toString(QStringLiteral("dd.MM.yyyy")),
            QVariant::fromValue(w.date));
        // Сохраняем реальный индекс в m_store, чтобы сортировка не ломала редактирование/удаление
        dateItem->setData(Qt::UserRole + 1, i);
        t->setItem(r, 0, dateItem);

        // 1: Упражнение (обычная строковая сортировка)
        t->setItem(r, 1, new QTableWidgetItem(w.exercise));
        // 2: Подходы (сортируется по количеству подходов)
        t->setItem(r, 2, new SortableTableItem(
                             setsSummary(w), w.sets.size()));
        // 3: Макс. вес (сортируется как число double)
        t->setItem(r, 3, new SortableTableItem(
                             w.maxWeightKg() > 0
                                 ? QStringLiteral("%1 кг").arg(w.maxWeightKg())
                                 : QStringLiteral("-"),
                             w.maxWeightKg()));

        for (int c = 0; c < t->columnCount(); ++c) {
            if (QTableWidgetItem *it = t->item(r, c))
                it->setFlags(it->flags() & ~Qt::ItemIsEditable);
        }
    }


    t->setSortingEnabled(wasSorting);
    updateExerciseFilter();
    applyFilters();
}

void MainWindow::updateExerciseFilter()
{
    if (!m_exerciseFilter)
        return;

    const QString prev = m_exerciseFilter->currentData().toString();
    m_exerciseFilter->blockSignals(true);
    m_exerciseFilter->clear();
    m_exerciseFilter->addItem(tr("Все упражнения"), QString());

    QSet<QString> uniqueEx;
    for (const Workout &w : m_store.items())
        uniqueEx.insert(w.exercise);
    QStringList sorted = uniqueEx.values();
    sorted.sort(Qt::CaseInsensitive);
    for (const QString &ex : sorted)
        m_exerciseFilter->addItem(ex, ex);

    int idx = m_exerciseFilter->findData(prev);
    m_exerciseFilter->setCurrentIndex(idx >= 0 ? idx : 0);
    m_exerciseFilter->blockSignals(false);
}

void MainWindow::applyFilters()
{
    QTableWidget *t = ui->tableWorkouts;
    const QString query = m_searchEdit ? m_searchEdit->text().trimmed().toLower() : QString();
    const QString exFilter = m_exerciseFilter ? m_exerciseFilter->currentData().toString() : QString();
    const int daysFilter = m_dateFilter ? m_dateFilter->currentData().toInt() : 0;
    const QDate today = QDate::currentDate();

    int visibleCount = 0;
    for (int r = 0; r < t->rowCount(); ++r) {
        bool match = true;

        // 1. Фильтр по упражнению
        if (!exFilter.isEmpty()) {
            auto *exItem = t->item(r, 1);
            if (!exItem || exItem->text() != exFilter)
                match = false;
        }

        // 2. Фильтр по дате
        if (match && daysFilter > 0) {
            auto *dateItem = t->item(r, 0);
            const QDate rowDate = dateItem ? dateItem->data(Qt::UserRole).toDate() : QDate();
            if (!rowDate.isValid() || rowDate.daysTo(today) > daysFilter - 1 || rowDate > today)
                match = false;
        }

        // 3. Текстовый поиск
        if (match && !query.isEmpty()) {
            bool textHit = false;
            for (int c = 0; c < t->columnCount() && !textHit; ++c) {
                if (auto *it = t->item(r, c))
                    textHit = it->text().toLower().contains(query);
            }
            match = textHit;
        }

        t->setRowHidden(r, !match);
        if (match)
            ++visibleCount;
    }

    statusBar()->showMessage(tr("Показано записей: %1 из %2").arg(visibleCount).arg(t->rowCount()));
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

void MainWindow::showWorkoutVibe()
{
    static const QStringList motivation = {
        tr("«Твоё тело может всё. Главное — убедить в этом свой разум!»"),
        tr("«Лучшая тренировка — та, которая всё-таки состоялась.»"),
        tr("«Не жди идеального момента. Бери гантели и создавай его!»"),
        tr("«Через час ты будешь гордиться собой. Просто начни!»"),
        tr("«Дисциплина побеждает мотивацию. Сегодня твой день!»")
    };

    static const QStringList excuses = {
        tr("«Сегодня ретроградный Меркурий — мышцы лучше не тревожить.»"),
        tr("«Диван сам себя не прижмёт. Ответственная работа на сегодня!»"),
        tr("«Кровать сказала, что скучает. Разве можно ей отказать?»"),
        tr("«Один день отдыха — это восстановление. А два — уже стратегия!»"),
        tr("«Вдруг на улице ветер? Лучше поберечь здоровье дома с чаем.»")
    };

    const bool goTrain = QRandomGenerator::global()->bounded(2) == 0;
    const QString text = goTrain
                             ? motivation.at(QRandomGenerator::global()->bounded(motivation.size()))
                             : excuses.at(QRandomGenerator::global()->bounded(excuses.size()));

    QMessageBox msg(this);
    msg.setWindowTitle(goTrain ? tr("🔥 Вайб: ИДЁМ В ЗАЛ!") : tr("😴 Вайб: СЕГОДНЯ ОТДЫХ"));
    msg.setText(text);
    msg.setIcon(goTrain ? QMessageBox::Information : QMessageBox::Question);
    msg.setStandardButtons(QMessageBox::Ok);
    msg.setMinimumWidth(360);
    msg.exec();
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

    // Обновляем цвета шапки AnimatedHeader и иконки кнопок под тему
    QColor iconColor;
    QColor deleteIconColor(229, 57, 53);

    switch (theme) {
    case DarkTheme:
        ui->header->setColors(QColor(30, 58, 95), QColor(33, 150, 243));
        iconColor = QColor(144, 202, 249);
        qApp->setStyleSheet(darkQss + R"(
            QMenuBar, QMenu { background-color: #16181d; color: #e2e8f0; }
            QMenuBar::item:selected, QMenu::item:selected { background-color: #1e3a5f; }
            QComboBox::drop-down { border: none; width: 22px; }
        )");
        break;

    case MaleTheme:
        ui->header->setColors(QColor(0, 120, 48), QColor(0, 200, 83));
        iconColor = QColor(74, 222, 128);
        qApp->setStyleSheet(maleQss + R"(
            QMenuBar, QMenu { background-color: #090d0b; color: #d9f2e4; }
            QMenuBar::item:selected, QMenu::item:selected { background-color: #00a843; color: #ffffff; }
            QComboBox::drop-down { border: none; width: 22px; }
        )");
        break;

    case FemaleTheme:
        ui->header->setColors(QColor(236, 64, 122), QColor(244, 143, 177));
        iconColor = QColor(216, 27, 96);
        deleteIconColor = QColor(194, 24, 91);
        qApp->setStyleSheet(femaleQss + R"(
            QMenuBar, QMenu { background-color: #fff6f9; color: #4a2535; }
            QMenuBar::item:selected, QMenu::item:selected { background-color: #fce4ec; color: #880e4f; }
            QComboBox::drop-down { border: none; width: 22px; }
        )");
        break;

    case LightTheme:
    default:
        ui->header->setColors(QColor(33, 150, 243), QColor(0, 200, 83));
        iconColor = QColor(33, 150, 243);
        qApp->setStyleSheet(lightQss + R"(
            QMenuBar, QMenu { background-color: #f4f6fa; color: #1e2430; }
            QMenuBar::item:selected, QMenu::item:selected { background-color: #e3f2fd; }
            QComboBox::drop-down { border: none; width: 22px; }
        )");
        break;
    }

    ui->btnAdd->setIcon(makeButtonIcon("add", Qt::white));
    ui->btnEdit->setIcon(makeButtonIcon("edit", iconColor));
    ui->btnDelete->setIcon(makeButtonIcon("delete", deleteIconColor));
    ui->btnExportCsv->setIcon(makeButtonIcon("csv", iconColor));
    ui->btnChart->setIcon(makeButtonIcon("chart", theme == FemaleTheme ? QColor(236, 64, 122) : QColor(0, 200, 83)));
}
