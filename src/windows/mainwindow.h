/**
 * @file mainwindow.h
 * @brief Заголовочный файл главного окна приложения «Дневник тренировок».
 *
 * @class MainWindow
 * Отвечает за отображение таблицы тренировок с сортировкой и фильтрацией
 * (по упражнению, дате и текстовому поиску), главное меню, горячие клавиши,
 * переключение 4 тем оформления (QSS), сохранение настроек (QSettings),
 * фоновый импорт CSV и запросы к внешнему API погоды.
 */



#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QtGlobal>
#include <QMainWindow>
#include "workoutstore.h"
#include "toastnotification.h"
#include <QLineEdit>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
class QPropertyAnimation;
class QGraphicsOpacityEffect;
class QComboBox;
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT
    Q_PROPERTY(qreal buttonsOpacity READ buttonsOpacity WRITE setButtonsOpacity)

public:
    enum Theme {
        LightTheme = 0,
        DarkTheme = 1,
        MaleTheme = 2,
        FemaleTheme = 3
    };

    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    qreal buttonsOpacity() const { return m_buttonsOpacity; }
    void setButtonsOpacity(qreal v);

private slots:
    void showWorkoutVibe();
    void onTableClicked();
    void addWorkout();
    void editWorkout();
    void deleteWorkout();
    void exportCsv();
    void refreshTable();
    void onThemeChanged(int index);
    void applyFilters();
    void updateExerciseFilter();

protected:
    void showEvent(QShowEvent *event) override;

private:
    void setupAdaptiveLayout();
    void setupFadeInAnimation();
    void applyTheme(Theme theme);
    bool isDarkPalette() const;
    void pulseRow(int row);
    int  selectedRow() const;
    bool saveStore();

    Ui::MainWindow *ui;
    WorkoutStore m_store;

    Theme m_currentTheme = LightTheme;
    QComboBox *m_themeCombo = nullptr;
    ToastNotification *m_toast = nullptr;
    QLineEdit *m_searchEdit = nullptr;
    QComboBox *m_exerciseFilter = nullptr;
    QComboBox *m_dateFilter = nullptr;


    QPropertyAnimation *m_fadeAnim = nullptr;
    QGraphicsOpacityEffect *m_fadeEffect = nullptr;
    qreal m_buttonsOpacity = 1.0;

    QTimer *m_pulseTimer = nullptr;
    int m_pulseStep = 0;
    int m_pulsedRow = -1;
};

#endif // MAINWINDOW_H
