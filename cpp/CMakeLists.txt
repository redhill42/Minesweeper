cmake_minimum_required(VERSION 3.16)
project(minesweeper LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

set(SOURCES
    src/core/game_engine.cpp
    src/ui/main.cpp
    src/ui/main_window.cpp
    src/ui/board_pane.cpp
    src/ui/digit_pane.cpp
    src/ui/solver_dialog.cpp
)

set(HEADERS
    src/core/cell.hpp
    src/core/board.hpp
    src/core/board_data.hpp
    src/core/game_engine.hpp
    src/ui/main_window.hpp
    src/ui/board_pane.hpp
    src/ui/digit_pane.hpp
    src/ui/solver_dialog.hpp
)

set(RESOURCES
    resources/minesweeper.qrc
)

add_executable(minesweeper ${SOURCES} ${HEADERS} ${RESOURCES})

target_include_directories(minesweeper PRIVATE src)

target_link_libraries(minesweeper PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets)
