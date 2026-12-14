cmake_minimum_required(VERSION 3.25)

project(PhotoDuel
    VERSION 1.1.0
    DESCRIPTION "Groups near-duplicate photos and keeps the best of each group"
    HOMEPAGE_URL "https://github.com/torresflo/Photo-Duel"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(PHOTO_DUEL_APPLICATION_ID io.github.torresflo.PhotoDuel)

if(WIN32)
    # Portable layout: the executable sits at the package root, next to the Qt libraries.
    set(CMAKE_INSTALL_BINDIR ".")
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Sql Widgets Concurrent Test)
if(NOT WIN32)
    find_package(Qt6 6.8 REQUIRED COMPONENTS DBus)
endif()
qt_standard_project_setup()

find_package(onnxruntime 1.32 REQUIRED CONFIG)
include(cmake/OnnxRuntime.cmake)

enable_testing()

add_subdirectory(src/core)
add_subdirectory(src/app)
add_subdirectory(tools)
add_subdirectory(tests)

include(cmake/Packaging.cmake)
