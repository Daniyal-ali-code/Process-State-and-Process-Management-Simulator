cmake_minimum_required(VERSION 3.16)
project(ProcessManagementSimulator VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt's meta-object compiler (moc) runs automatically on headers that use Q_OBJECT.
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(ProcessManagementSimulator
    src/main.cpp
    src/MainWindow.h        src/MainWindow.cpp
    src/Process.h           src/Process.cpp
    src/ProcessManager.h    src/ProcessManager.cpp
    src/Scheduler.h         src/scheduler.cpp
    src/SimulationEngine.h  src/SimulationEngine.cpp
    src/StateDiagram.h      src/StateDiagram.cpp
    src/GanttChart.h        src/GanttChart.cpp
    src/ProcessTableModel.h
    src/Theme.h
)

target_link_libraries(ProcessManagementSimulator PRIVATE Qt6::Widgets)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(ProcessManagementSimulator PRIVATE -Wall -Wextra)
endif()
