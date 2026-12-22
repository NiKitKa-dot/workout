cmake_minimum_required(VERSION 3.16)
project(workout VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Sql Network Concurrent)

qt_add_executable(workout
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
    src/mainwindow.ui
    src/animatedheader.cpp
    src/animatedheader.h
    src/progresschartwidget.cpp
    src/progresschartwidget.h
    src/toastnotification.cpp
    src/toastnotification.h
    src/workout.cpp
    src/workout.h
    src/workoutdialog.cpp
    src/workoutdialog.h
    src/workoutstore.cpp
    src/workoutstore.h
    resources.qrc
)

target_include_directories(workout PRIVATE src)
target_link_libraries(workout PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Sql
    Qt6::Network
    Qt6::Concurrent
)
# Unit-тесты (Qt Test)
find_package(Qt6 COMPONENTS Test)
if(Qt6Test_FOUND)
    enable_testing()
    qt_add_executable(tst_workout
        tests/tst_workout.cpp
        src/workout.cpp
        src/workout.h
        src/workoutstore.cpp
        src/workoutstore.h
    )
    target_include_directories(tst_workout PRIVATE src)
    target_link_libraries(tst_workout PRIVATE
        Qt6::Core
        Qt6::Sql
        Qt6::Test
    )
    add_test(NAME tst_workout COMMAND tst_workout)
endif()


