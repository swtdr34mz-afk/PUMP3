# PUMP3's engine tests, without JUCE:  cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests
cmake_minimum_required(VERSION 3.22)
project(PUMP3Tests LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_executable(engine_tests engine_tests.cpp ../core/Pump.cpp)
if(NOT MSVC)
    target_compile_options(engine_tests PRIVATE -Wall -Wextra -O2)
endif()
