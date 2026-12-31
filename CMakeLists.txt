cmake_minimum_required(VERSION 3.10)
project(ChessEngine)

set(CMAKE_CXX_STANDARD 17)

# Default to an optimised build; without this CMake compiles with no optimisation at all
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include_directories(include)

find_package(Threads REQUIRED)

add_executable(chess
    src/main.cpp
    src/Uci.cpp
    src/Interactive.cpp
    src/Bench.cpp
    src/Board.cpp
    src/MoveGen.cpp
    src/Search.cpp
    src/Evaluate.cpp
)

target_link_libraries(chess PRIVATE Threads::Threads)
