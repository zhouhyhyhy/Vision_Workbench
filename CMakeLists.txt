cmake_minimum_required(VERSION 3.16)

project(vision-workbench VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(NOT CMAKE_PREFIX_PATH)
    set(CMAKE_PREFIX_PATH "D:/qt/Qt5.14.2/5.14.2/msvc2017_64")
endif()

find_package(Qt5 5.14 REQUIRED COMPONENTS Widgets Sql)

set(APP_SOURCES
    src/main.cpp
    src/ui/src/MainWindow.cpp
    src/ui/src/ImageListModel.cpp
    src/infra/db/src/Database.cpp
    src/infra/infer/src/ModelEngine.cpp
    src/infra/infer/src/InferenceWorker.cpp
)

# AUTOMOC needs Q_OBJECT headers listed explicitly once they leave the .cpp directory.
set(APP_HEADERS
    src/domain/include/domain/CancelToken.h
    src/domain/include/domain/JobStatus.h
    src/domain/include/domain/RecognitionRecord.h
    src/ui/include/ui/MainWindow.h
    src/ui/include/ui/ImageListModel.h
    src/infra/db/include/infra/db/Database.h
    src/infra/infer/include/infra/infer/ModelEngine.h
    src/infra/infer/include/infra/infer/InferenceWorker.h
)

add_executable(vision-workbench ${APP_SOURCES} ${APP_HEADERS})

target_include_directories(vision-workbench PRIVATE
    src/domain/include
    src/ui/include
    src/infra/db/include
    src/infra/infer/include
)

target_link_libraries(vision-workbench PRIVATE
    Qt5::Widgets
    Qt5::Sql
)

if(MSVC)
    target_compile_options(vision-workbench PRIVATE /W4 /utf-8)
else()
    target_compile_options(vision-workbench PRIVATE -Wall -Wextra -Wpedantic)
endif()

set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT vision-workbench)
