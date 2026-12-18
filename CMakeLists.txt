cmake_minimum_required (VERSION 2.6)

project (conveyor)

SET(GCC_COMPILE_FLAGS "-std=c++11 -pthread -O2")
SET(GCC_LINK_FLAGS    "-pthread")

find_package(Boost REQUIRED)
include_directories(${Boost_INCLUDE_DIRS})

enable_testing()
find_package(GTest REQUIRED)
include_directories(${GTEST_INCLUDE_DIRS})

include_directories ("${PROJECT_SOURCE_DIR}/../autocheck-master/include")

SET( CMAKE_CXX_FLAGS  "${CMAKE_CXX_FLAGS} ${GCC_COMPILE_FLAGS}" )
SET( CMAKE_EXE_LINKER_FLAGS  "${CMAKE_EXE_LINKER_FLAGS} ${GCC_LINK_FLAGS}" )

add_executable(conveyor_test test.cpp)
TARGET_LINK_LIBRARIES(conveyor_test gtest)

if(CMAKE_COMPILER_IS_GNUCXX)
if(${CMAKE_CXX_COMPILER_VERSION} LESS 4.9)
message("g++ compiler version is less than 4.9; example sgrep cannot be built due to lack of regex support in g++")
else(${CMAKE_CXX_COMPILER_VERSION} LESS 4.9)
add_executable(sgrep sgrep.cpp)
endif(${CMAKE_CXX_COMPILER_VERSION} LESS 4.9)
endif(CMAKE_COMPILER_IS_GNUCXX)

install (FILES barriers.h belt.h conveyor.h par.h seq.h thread_func.h worker.h DESTINATION include)

add_test (test conveyor_test)



