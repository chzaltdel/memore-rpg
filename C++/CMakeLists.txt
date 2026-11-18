cmake_minimum_required(VERSION 3.16)
project(memore_rpg LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
foreach(OUTPUTCONFIG IN LISTS CMAKE_CONFIGURATION_TYPES)
    string(TOUPPER "${OUTPUTCONFIG}" OUTPUTCONFIG)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${OUTPUTCONFIG} "${CMAKE_CURRENT_SOURCE_DIR}")
endforeach()

set(CORE_SOURCES
    src/ansi.cpp
    src/game.cpp
    src/loader.cpp
    src/loop.cpp
    src/names.cpp
    src/parser.cpp
    src/render.cpp
    src/rng.cpp
    src/summary.cpp
    src/validate.cpp
)

add_library(memore_core STATIC ${CORE_SOURCES})
target_include_directories(memore_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
if(MSVC)
    target_compile_options(memore_core PRIVATE /W4 /utf-8)
else()
    target_compile_options(memore_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(memore-rpg src/main.cpp)
target_link_libraries(memore-rpg PRIVATE memore_core)

enable_testing()
add_executable(test_runner tests/test_main.cpp)
target_link_libraries(test_runner PRIVATE memore_core)
add_test(NAME memore_cpp_tests COMMAND test_runner)
