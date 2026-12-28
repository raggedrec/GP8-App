cmake_minimum_required(VERSION 3.22)

# Not called VERSION: Macs and Windows ignore case, and would take it for the C++ header <version>.
file(STRINGS VERSION.txt RACK_VERSION LIMIT_COUNT 1)
project(RackEight VERSION ${RACK_VERSION} LANGUAGES C CXX)

option(BUILD_PLUGIN "Build the app and the plugin" ON)
include(CTest)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# On Windows, carry Microsoft's runtime inside the app, so there is nothing else to install.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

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
set_target_properties(engine PROPERTIES POSITION_INDEPENDENT_CODE ON)  # it goes inside the plugin

# Program code of its own for every circuit, written by the solver from its own lists. See engine/CircuitCode.h.
add_executable(write_code tools/write_code.cpp engine/CodeWriter.cpp)
target_link_libraries(write_code PRIVATE engine rack_warnings)
set(CIRCUIT_CODE ${CMAKE_BINARY_DIR}/generated/CircuitCode.cpp)
add_custom_command(OUTPUT ${CIRCUIT_CODE} COMMAND write_code ${CIRCUIT_CODE} DEPENDS write_code VERBATIM)
add_library(circuit_code STATIC ${CIRCUIT_CODE})
target_link_libraries(circuit_code PUBLIC engine PRIVATE rack_warnings)
set_target_properties(circuit_code PROPERTIES POSITION_INDEPENDENT_CODE ON)

# JUCE's modules have to be compiled into each program that uses them, so "unit" is a list of sources, not a library.
set(UNIT_SOURCES unit/Chorus.cpp unit/Compressor.cpp unit/Controls.cpp unit/Converter.cpp unit/Delay.cpp unit/Distortion.cpp unit/Effect.cpp
    unit/Equalizer.cpp unit/ExactFilter.cpp unit/Filter.cpp unit/Outputs.cpp unit/Overdrive.cpp unit/Phaser.cpp unit/PhaserSweep.cpp unit/Rack.cpp unit/ToneChip.cpp)
list(TRANSFORM UNIT_SOURCES PREPEND ${CMAKE_SOURCE_DIR}/)
get_target_property(OUR_WARNINGS rack_warnings INTERFACE_COMPILE_OPTIONS)
set_source_files_properties(${UNIT_SOURCES} PROPERTIES COMPILE_OPTIONS "${OUR_WARNINGS}")
add_library(unit INTERFACE)
target_sources(unit INTERFACE ${UNIT_SOURCES})
target_link_libraries(unit INTERFACE circuit_code engine juce::juce_dsp)

# For our own command-line programs. The plugin gets its settings from juce_add_plugin.
add_library(unit_program INTERFACE)
target_link_libraries(unit_program INTERFACE unit)
target_compile_definitions(unit_program INTERFACE
    JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 JUCE_STANDALONE_APPLICATION=1 JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)

if(BUILD_TESTING)
    add_executable(engine_tests tests/NetlistTests.cpp tests/LinearSolverTests.cpp tests/DeviceSolverTests.cpp
        tests/CircuitCodeTests.cpp)
    target_link_libraries(engine_tests PRIVATE circuit_code engine rack_warnings Catch2::Catch2WithMain)
    include(Catch)
    catch_discover_tests(engine_tests)

    set(UNIT_TESTS tests/ControlsTests.cpp tests/ConverterTests.cpp tests/ChorusTests.cpp tests/DelayTests.cpp tests/EffectTests.cpp tests/PlayingTests.cpp tests/ReferenceTests.cpp
        tests/RolandTests.cpp)
    set_source_files_properties(${UNIT_TESTS} PROPERTIES COMPILE_OPTIONS "${OUR_WARNINGS}")
    add_executable(unit_tests ${UNIT_TESTS})
    target_link_libraries(unit_tests PRIVATE unit_program Catch2::Catch2WithMain)
    target_compile_definitions(unit_tests PRIVATE
        REFERENCE_DIR="${CMAKE_SOURCE_DIR}/tests/reference" TOOLS_DIR="${CMAKE_SOURCE_DIR}/tools")
    catch_discover_tests(unit_tests)
endif()

add_executable(bench tools/bench.cpp)
target_link_libraries(bench PRIVATE unit_program)

if(BUILD_PLUGIN)
    # The name and the codes come from Branding.h, so there is one place to change them.
    file(READ plugin/Branding.h BRANDING)
    foreach(key ProductName CompanyName BundleId ManufacturerCode PluginCode)
        if(NOT BRANDING MATCHES "k${key} = \"([^\"]+)\"")
            message(FATAL_ERROR "plugin/Branding.h has no k${key}")
        endif()
        set(BRAND_${key} "${CMAKE_MATCH_1}")
    endforeach()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS plugin/Branding.h VERSION.txt)

    juce_add_plugin(RackEight
        PRODUCT_NAME "${BRAND_ProductName}"
        COMPANY_NAME "${BRAND_CompanyName}"
        BUNDLE_ID "${BRAND_BundleId}"
        PLUGIN_MANUFACTURER_CODE ${BRAND_ManufacturerCode}
        PLUGIN_CODE ${BRAND_PluginCode}
        FORMATS Standalone VST3 AU
        NEEDS_MIDI_INPUT TRUE
        VST3_CATEGORIES Fx Distortion
        AU_MAIN_TYPE kAudioUnitType_Effect
        MICROPHONE_PERMISSION_ENABLED TRUE
        MICROPHONE_PERMISSION_TEXT "${BRAND_ProductName} needs your guitar input.")
    set(PLUGIN_SOURCES plugin/PluginProcessor.cpp plugin/RackEditor.cpp plugin/DotMatrix.cpp plugin/Patch.cpp plugin/PatchBank.cpp
        plugin/FrontPanel.cpp plugin/RackMessages.cpp plugin/RealRack.cpp plugin/RealRackWindow.cpp)
    set_source_files_properties(${PLUGIN_SOURCES} PROPERTIES COMPILE_OPTIONS "${OUR_WARNINGS}")
    target_sources(RackEight PRIVATE ${PLUGIN_SOURCES})
    target_compile_definitions(RackEight PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_JACK=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    juce_add_binary_data(PanelData SOURCES plugin/fonts/Inter-SemiBold.otf plugin/factory-patches.csv)
    set_target_properties(PanelData PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_link_libraries(RackEight PRIVATE unit PanelData juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)

    if(BUILD_TESTING)
        set(PLUGIN_TESTS tests/PatchTests.cpp tests/PatchBankTests.cpp tests/ProcessorTests.cpp
            tests/FrontPanelTests.cpp tests/PanelTests.cpp tests/RackMessagesTests.cpp
            tests/RealRackTests.cpp)
        set_source_files_properties(${PLUGIN_TESTS} PROPERTIES COMPILE_OPTIONS "${OUR_WARNINGS}")
        add_executable(plugin_tests ${PLUGIN_TESTS})
        target_link_libraries(plugin_tests PRIVATE RackEight engine Catch2::Catch2WithMain)
        target_include_directories(plugin_tests PRIVATE $<TARGET_PROPERTY:RackEight,INCLUDE_DIRECTORIES>)
        target_compile_definitions(plugin_tests PRIVATE $<TARGET_PROPERTY:RackEight,COMPILE_DEFINITIONS>)
        catch_discover_tests(plugin_tests)
    endif()
endif()
