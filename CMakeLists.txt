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
option (DC_BUILD_TOOLS "Build the command-line tools, such as GrooveTool" ON)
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

# farbot is header-only. Its own CMakeLists.txt changes global compiler flags, so we only download
# it and wrap the headers in our own target. SYSTEM keeps its headers out of our strict warnings.
# GIT_SUBMODULES names a non-submodule path so its googletest submodule is not cloned.
CPMAddPackage (
    NAME farbot
    GITHUB_REPOSITORY hogliux/farbot
    GIT_TAG 7a4c5d6199768bfc9c2fa5a4f53dfdbbedfbfcd7
    GIT_SUBMODULES "include"
    DOWNLOAD_ONLY YES)
add_library (farbot INTERFACE)
add_library (farbot::farbot ALIAS farbot)
target_include_directories (farbot SYSTEM INTERFACE "${farbot_SOURCE_DIR}/include")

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
