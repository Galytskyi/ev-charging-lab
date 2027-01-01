# EV Charging Lab: a C++17 service that simulates a network of charging
# stations for electric vehicles.
#
# This file is the only place that holds the version of the product. CMake
# passes it to the code as a compile definition, the build stops when the
# definition is missing, and a test checks that the service reports the same
# number.
#
# Build with a preset from CMakePresets.json, for example:
#
#   cmake --preset windows-vs2019-release
#   cmake --build --preset windows-vs2019-release
#   ctest --preset windows-vs2019-release

cmake_minimum_required(VERSION 3.20)

project(ev_charging_lab VERSION 0.5.0 LANGUAGES CXX)

# Visual Studio shows the projects of the solution in folders, not in one
# flat list: each CMakeLists.txt puts its targets into a folder with the
# target property FOLDER (Service, Service/Modules, Station, Tests, Third
# party). CMake puts its own targets ALL_BUILD, RUN_TESTS and ZERO_CHECK
# into the folder CMakePredefinedTargets. Other generators ignore folders.
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Sources are UTF-8, and text stays UTF-8 inside the program. MSVC reads a
# source file in the local code page unless it is told otherwise, so every
# target, the third-party ones included, gets /utf-8. GCC reads UTF-8 by
# default.
add_compile_options("$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

# The warnings of the project's own code. A warning stops the build, so the
# build stays clean. Only the project's targets link this target: the
# third-party libraries are built with their own settings, and their headers
# reach the code as system headers, whose warnings the compilers do not show.
add_library(ev_charging_warnings INTERFACE)
target_compile_options(ev_charging_warnings
    INTERFACE
        "$<$<CXX_COMPILER_ID:MSVC>:/W4;/WX>"
        # Visual Studio compiles the files of a target on all the cores.
        "$<$<CXX_COMPILER_ID:MSVC>:/MP>"
        "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Werror>")

# The wrapper targets of the third-party libraries: the code reaches a
# library only through them.
include(cmake/dependencies.cmake)

add_subdirectory(src)

# The station program ev-charging-station, which uses some modules of src/.
add_subdirectory(station)

# The tests, run with ctest.
enable_testing()
add_subdirectory(tests)
