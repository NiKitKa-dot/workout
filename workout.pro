# ---------------------------------------------------------------
# workout.pro — сборочный файл qmake для проекта «Дневник тренировок»
# Открывается в Qt Creator: Файл -> Открыть проект или файл...
# Кроссплатформенность: Desktop (Win/Linux/macOS) + Android/iOS
# ---------------------------------------------------------------
QT += core gui widgets sql network concurrent
CONFIG += c++17

INCLUDEPATH += src src/core src/storage src/widgets src/windows

SOURCES += \
    src/main.cpp \
    src/core/workout.cpp \
    src/storage/workoutstore.cpp \
    src/widgets/animatedheader.cpp \
    src/widgets/progresschartwidget.cpp \
    src/widgets/toastnotification.cpp \
    src/windows/mainwindow.cpp \
    src/windows/workoutdialog.cpp

HEADERS += \
    src/core/workout.h \
    src/storage/workoutstore.h \
    src/widgets/animatedheader.h \
    src/widgets/progresschartwidget.h \
    src/widgets/toastnotification.h \
    src/windows/mainwindow.h \
    src/windows/workoutdialog.h

FORMS += \
    src/windows/mainwindow.ui

RESOURCES += \
    resources/resources.qrc
