cmake_minimum_required(VERSION 3.18)
project(RLEval LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(RLEVAL_WERROR "Treat compiler warnings as errors" OFF)

# Compiler warnings for all targets of this project.
add_library(rleval_warnings INTERFACE)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" OR CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  target_compile_options(rleval_warnings INTERFACE
    -Wall -Wextra -pedantic -Wconversion -Wsign-conversion -Wshadow
    -Wfloat-equal -Wmissing-declarations -Wold-style-cast -Woverloaded-virtual
    -Wformat=2
    $<$<BOOL:${RLEVAL_WERROR}>:-Werror>
  )
endif()

# Eigen: a system installation if there is one, else download Eigen 3.4.0.
# No version in find_package: Eigen 3.3, 3.4 and 5.x all work, but Eigen's
# version file only accepts requests with the same major version.
find_package(Eigen3 QUIET NO_MODULE)
if(NOT TARGET Eigen3::Eigen)
  include(FetchContent)
  FetchContent_Declare(eigen
    URL https://gitlab.com/libeigen/eigen/-/archive/3.4.0/eigen-3.4.0.tar.gz
    URL_HASH SHA256=8586084f71f9bde545ee7fa6d00288b264a2b7ac3607b974e54d13e7162c1c72
    # Header-only: use the sources without running Eigen's own CMake files.
    SOURCE_SUBDIR do-not-configure)
  FetchContent_MakeAvailable(eigen)
  add_library(Eigen3::Eigen INTERFACE IMPORTED)
  target_include_directories(Eigen3::Eigen SYSTEM INTERFACE "${eigen_SOURCE_DIR}")
  message(STATUS "Using Eigen 3.4.0 from ${eigen_SOURCE_DIR}")
endif()

find_package(Threads REQUIRED)

add_library(rleval_core
  src/Benchmark.cpp
  src/Acrobot.cpp
  src/CartPole.cpp
  src/CartPoleSwingUp.cpp
  src/DoublePole.cpp
  src/MountainCar.cpp
  src/Pendulum.cpp
  src/PointMass.cpp
  src/Statistics.cpp
)
target_include_directories(rleval_core PUBLIC include)
target_link_libraries(rleval_core
  PUBLIC Eigen3::Eigen Threads::Threads
  PRIVATE rleval_warnings)

add_executable(rleval apps/rleval.cpp)
target_link_libraries(rleval PRIVATE rleval_core rleval_warnings)

option(RLEVAL_BUILD_EXAMPLES "Build the examples" ON)
if(RLEVAL_BUILD_EXAMPLES)
  add_executable(Quickstart examples/Quickstart.cpp)
  target_link_libraries(Quickstart PRIVATE rleval_core rleval_warnings)
endif()

include(CTest)
if(BUILD_TESTING)
  add_executable(UnitTests tests/UnitTests.cpp)
  target_link_libraries(UnitTests PRIVATE rleval_core rleval_warnings)
  add_test(NAME UnitTests COMMAND UnitTests)
endif()
