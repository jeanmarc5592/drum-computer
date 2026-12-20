cmake_minimum_required (VERSION 3.25)

project (DrumComputer VERSION 0.0.1 LANGUAGES C CXX)

set (CMAKE_CXX_STANDARD 20)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
set (CMAKE_CXX_EXTENSIONS OFF)
set (CMAKE_EXPORT_COMPILE_COMMANDS ON)
set (CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")

option (DC_BUILD_APP "Build the DrumComputer GUI app" ON)
option (DC_BUILD_TESTS "Build the engine unit tests" ON)
option (DC_BUILD_BENCHMARKS "Build the engine benchmarks" OFF)
option (DC_ENABLE_LTO "Link-time optimisation for the app in Release builds (CI may turn it off to save time)" ON)
option (DC_ENABLE_SANITIZERS "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option (DC_ENABLE_RTSAN "Build with RealtimeSanitizer (Clang >= 20, not on Windows)" OFF)

# ccache speeds up rebuilds and the pre-commit hook.
find_program (CCACHE_PROGRAM ccache)
if (CCACHE_PROGRAM)
    set (CMAKE_C_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
    set (CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
endif()

# Keep downloaded dependencies outside the build tree so clean builds do not refetch them.
if (NOT CPM_SOURCE_CACHE AND NOT DEFINED ENV{CPM_SOURCE_CACHE})
    if (DEFINED ENV{HOME})
        set (dcCacheHome "$ENV{HOME}")
    else()
        file (TO_CMAKE_PATH "$ENV{USERPROFILE}" dcCacheHome)
    endif()
    set (CPM_SOURCE_CACHE "${dcCacheHome}/.cache/CPM" CACHE PATH "Download cache for CPM dependencies" FORCE)
endif()

include (cmake/CPM.cmake)
include (cmake/Sanitizers.cmake)

CPMAddPackage (
    NAME JUCE
    GITHUB_REPOSITORY juce-framework/JUCE
    GIT_TAG 9.0.7
    GIT_SHALLOW ON)

add_subdirectory (engine)

if (DC_BUILD_APP)
    add_subdirectory (app)
endif()

if (DC_BUILD_TESTS OR DC_BUILD_BENCHMARKS)
    CPMAddPackage (
        NAME Catch2
        GITHUB_REPOSITORY catchorg/Catch2
        GIT_TAG v3.16.1
        GIT_SHALLOW ON
        SYSTEM YES)
    list (APPEND CMAKE_MODULE_PATH "${Catch2_SOURCE_DIR}/extras")
endif()

if (DC_BUILD_TESTS)
    enable_testing()
    add_subdirectory (tests)
endif()

if (DC_BUILD_BENCHMARKS)
    add_subdirectory (benchmarks)
endif()
