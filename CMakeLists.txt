cmake_minimum_required(VERSION 3.15)

project (bdd_benchmarks
  VERSION 1
  DESCRIPTION "A collection of comparable BDD Benchmarks"
)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/bin")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE "${PROJECT_SOURCE_DIR}/bin")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Default build type: Release" FORCE)
endif()

# ============================================================================ #
# Compiler settings
# ============================================================================ #
message(STATUS "")
message(STATUS "CMake build configuration for BDD Benchmarks")
message(STATUS "  OS:                   ${CMAKE_SYSTEM_NAME}")
message(STATUS "  Compiler:             ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "  |  C Flags:           ${CMAKE_C_FLAGS}")
message(STATUS "  |  CXX Flags:         ${CMAKE_CXX_FLAGS}")
message(STATUS "  |  EXE Linker Flags:  ${CMAKE_EXE_LINKER_FLAGS}")

message(STATUS "  Options:")

option(BDD_BENCHMARK_GRENDEL "Build for Grendel cluster" OFF)
message(STATUS "  |  Grendel:           ${BDD_BENCHMARK_GRENDEL}")

option(BDD_BENCHMARK_INCL_INIT "Include initialisation time in total" OFF)
message(STATUS "  |  Incl. Init:        ${BDD_BENCHMARK_INCL_INIT}")

option(BDD_BENCHMARK_STATS "Build with printing of verbose statistics (ruins time measurements)" OFF)
message(STATUS "  |  Statistics:        ${BDD_BENCHMARK_STATS}")
if (BDD_BENCHMARK_STATS)
  message(WARN " | NOTE: THIS MAKES ANY REPORTED TIME MEASUREMENTS NOT REPRESENTATIVE!")
endif(BDD_BENCHMARK_STATS)

option(BDD_BENCHMARK_WAIT "Wait to exit program until enter has been pressed." OFF)
message(STATUS "  |  Waiting:           ${BDD_BENCHMARK_WAIT}")

message(STATUS "")

# ============================================================================ #
# External
# ============================================================================ #

# MATA (only BDD package compiled in this repo)
option(MATA "Build for Mata" ON)

if (MATA AND NOT TARGET libmata)
  set(MATA_WITH_CUDD OFF CACHE BOOL "" FORCE)
  set(MATA_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(MATA_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(MATA_BUILD_PYTHON OFF CACHE BOOL "" FORCE)

  add_subdirectory(external/mata mata EXCLUDE_FROM_ALL)
  include_directories(${PROJECT_SOURCE_DIR}/external/mata/include)
endif()

# ---------------------------------------------------------------------------- #
# BLIF parser
add_subdirectory(external/blifparse libblifparse EXCLUDE_FROM_ALL)

# Boost
find_package(Boost REQUIRED)

# XML parser
add_subdirectory(external/pugixml pugixml EXCLUDE_FROM_ALL)

# ============================================================================ #
# Benchmarks
# ============================================================================ #
add_subdirectory(src)

# ============================================================================ #
# Formatting
# ============================================================================ #
include(cmake/clang-cxx-dev-tools.cmake)