cmake_minimum_required(VERSION 3.22)

file(STRINGS VERSION RACK_VERSION LIMIT_COUNT 1)
project(RackEight VERSION ${RACK_VERSION} LANGUAGES CXX)

option(BUILD_PLUGIN "Build the app and the plugin" ON)
include(CTest)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(cmake/Dependencies.cmake)

# Warnings for our own code only.
add_library(rack_warnings INTERFACE)
if(MSVC)
    target_compile_options(rack_warnings INTERFACE /W4)
else()
    target_compile_options(rack_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
endif()

# The circuits, embedded as text.
set(CIRCUIT_DIR ${CMAKE_SOURCE_DIR}/circuits)
set(CIRCUIT_HEADER ${CMAKE_BINARY_DIR}/generated/CircuitText.h)
file(GLOB CIRCUIT_FILES CONFIGURE_DEPENDS ${CIRCUIT_DIR}/*.cir ${CIRCUIT_DIR}/*.lib)
add_custom_command(
    OUTPUT ${CIRCUIT_HEADER}
    COMMAND ${CMAKE_COMMAND} -DOUT=${CIRCUIT_HEADER} -DDIR=${CIRCUIT_DIR}
            -P ${CMAKE_SOURCE_DIR}/cmake/EmbedCircuits.cmake
    DEPENDS ${CIRCUIT_FILES} cmake/EmbedCircuits.cmake
    VERBATIM)

add_library(engine STATIC engine/Netlist.cpp engine/Solver.cpp ${CIRCUIT_HEADER})
target_include_directories(engine PUBLIC ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(engine PRIVATE rack_warnings)

add_library(unit STATIC unit/Controls.cpp)
target_link_libraries(unit PUBLIC engine PRIVATE rack_warnings)

if(BUILD_TESTING)
    add_executable(engine_tests tests/NetlistTests.cpp tests/LinearSolverTests.cpp tests/DeviceSolverTests.cpp)
    target_link_libraries(engine_tests PRIVATE engine rack_warnings Catch2::Catch2WithMain)
    include(Catch)
    catch_discover_tests(engine_tests)

    add_executable(unit_tests tests/ControlsTests.cpp)
    target_link_libraries(unit_tests PRIVATE unit rack_warnings Catch2::Catch2WithMain)
    catch_discover_tests(unit_tests)
endif()
