cmake_minimum_required(VERSION 3.22)

file(STRINGS VERSION RACK_VERSION LIMIT_COUNT 1)
project(RackEight VERSION ${RACK_VERSION} LANGUAGES C CXX)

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

# JUCE's modules have to be compiled into each program that uses them, so "unit" is a list of sources, not a library.
set(UNIT_SOURCES ${CMAKE_SOURCE_DIR}/unit/Controls.cpp ${CMAKE_SOURCE_DIR}/unit/OverdriveUnit.cpp)
get_target_property(OUR_WARNINGS rack_warnings INTERFACE_COMPILE_OPTIONS)
set_source_files_properties(${UNIT_SOURCES} PROPERTIES COMPILE_OPTIONS "${OUR_WARNINGS}")
add_library(unit INTERFACE)
target_sources(unit INTERFACE ${UNIT_SOURCES})
target_link_libraries(unit INTERFACE engine juce::juce_dsp)

# For our own command-line programs. The plugin gets its settings from juce_add_plugin.
add_library(unit_program INTERFACE)
target_link_libraries(unit_program INTERFACE unit)
target_compile_definitions(unit_program INTERFACE
    JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 JUCE_STANDALONE_APPLICATION=1 JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)

if(BUILD_TESTING)
    add_executable(engine_tests tests/NetlistTests.cpp tests/LinearSolverTests.cpp tests/DeviceSolverTests.cpp)
    target_link_libraries(engine_tests PRIVATE engine rack_warnings Catch2::Catch2WithMain)
    include(Catch)
    catch_discover_tests(engine_tests)

    set(UNIT_TESTS tests/ControlsTests.cpp tests/RolandTests.cpp tests/ReferenceTests.cpp tests/PlayingTests.cpp)
    set_source_files_properties(${UNIT_TESTS} PROPERTIES COMPILE_OPTIONS "${OUR_WARNINGS}")
    add_executable(unit_tests ${UNIT_TESTS})
    target_link_libraries(unit_tests PRIVATE unit_program Catch2::Catch2WithMain)
    target_compile_definitions(unit_tests PRIVATE
        REFERENCE_CSV="${CMAKE_SOURCE_DIR}/tests/reference/overdrive.csv")
    catch_discover_tests(unit_tests)
endif()

add_executable(bench tools/bench.cpp)
target_link_libraries(bench PRIVATE unit_program)
