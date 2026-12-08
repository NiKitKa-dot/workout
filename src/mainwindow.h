#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include "workoutstore.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
class QPropertyAnimation;
class QGraphicsOpacityEffect;
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT
    // Свойство для QPropertyAnimation: прозрачность панели кнопок (0..1)
    Q_PROPERTY(qreal buttonsOpacity READ buttonsOpacity WRITE setButtonsOpacity)

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    qreal buttonsOpacity() const { return m_buttonsOpacity; }
    void setButtonsOpacity(qreal v);

private slots:
    void onTableClicked();   // «пульс» строки при выборе записи

    // ----- CRUD + CSV ---------------------------------------------------
    void addWorkout();
    void editWorkout();
    void deleteWorkout();
    void exportCsv();
    void refreshTable();     // перерисовка таблицы по сигналу modelChanged

protected:
    void showEvent(QShowEvent *event) override;

private:
    void setupAdaptiveLayout(); // QSizePolicy + addStretch() + отступы/spacing
    void setupFadeInAnimation();
    void pulseRow(int row);
    int  selectedRow() const;
    bool saveStore();          // запись JSON на диск

    Ui::MainWindow *ui;
    WorkoutStore m_store;      // модель данных (CRUD + CSV)

    // Плавное появление панели кнопок при старте приложения
    QPropertyAnimation *m_fadeAnim = nullptr;
    QGraphicsOpacityEffect *m_fadeEffect = nullptr;
    qreal m_buttonsOpacity = 1.0;

    // Подсветка выбранной строки таблицы (пошаговый эффект, где
    // QTimer уместен по рекомендациям — плавность не критична)
    QTimer *m_pulseTimer = nullptr;
    int m_pulseStep = 0;
    int m_pulsedRow = -1;
};

#endif // MAINWINDOW_H
