cmake_minimum_required (VERSION 3.10)

project (conveyor)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Boost CONFIG REQUIRED)
include_directories(${Boost_INCLUDE_DIRS})

enable_testing()
find_package(GTest REQUIRED)
include_directories(${GTEST_INCLUDE_DIRS})

include_directories ("${PROJECT_SOURCE_DIR}/../autocheck-master/include")

find_package(Threads REQUIRED)

add_executable(conveyor_test test.cpp)
target_link_libraries(conveyor_test GTest::gtest Threads::Threads)

add_executable(sgrep sgrep.cpp)
target_link_libraries(sgrep Threads::Threads)

install (FILES barriers.h belt.h conveyor.h map.h par.h seq.h thread_func.h worker.h DESTINATION include)

add_test (test conveyor_test)
