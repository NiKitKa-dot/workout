cmake_minimum_required(VERSION 3.16)
project(workout LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Sql Network Concurrent)

qt_add_executable(workout
    src/main.cpp
    src/core/workout.cpp
    src/core/workout.h
    src/storage/workoutstore.cpp
    src/storage/workoutstore.h
    src/widgets/animatedheader.cpp
    src/widgets/animatedheader.h
    src/widgets/progresschartwidget.cpp
    src/widgets/progresschartwidget.h
    src/widgets/toastnotification.cpp
    src/widgets/toastnotification.h
    src/windows/mainwindow.cpp
    src/windows/mainwindow.h
    src/windows/mainwindow.ui
    src/windows/workoutdialog.cpp
    src/windows/workoutdialog.h
    resources/resources.qrc
)

target_include_directories(workout PRIVATE
    src
    src/core
    src/storage
    src/widgets
    src/windows
)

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
        src/core/workout.cpp
        src/core/workout.h
        src/storage/workoutstore.cpp
        src/storage/workoutstore.h
    )
    target_include_directories(tst_workout PRIVATE src src/core src/storage)
    target_link_libraries(tst_workout PRIVATE
        Qt6::Core
        Qt6::Sql
        Qt6::Test
    )
    add_test(NAME tst_workout COMMAND tst_workout)
endif()
