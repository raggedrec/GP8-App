include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

# JUCE 9.0.7, pinned to its commit.
if(NOT BUILD_PLUGIN)
    set(JUCE_MODULES_ONLY ON)  # skips the parts that need window libraries
endif()
FetchContent_Declare(JUCE
    URL https://github.com/juce-framework/JUCE/archive/ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a.tar.gz)
FetchContent_MakeAvailable(JUCE)

# The app's audio settings list inputs one by one, because a guitar uses one. Outputs stay in pairs. JUCE has one switch
# for both, and its settings window does not let us reach it.
set(SELECTOR ${juce_SOURCE_DIR}/modules/juce_audio_utils/gui/juce_AudioDeviceSelectorComponent.cpp)
file(READ ${SELECTOR} SELECTOR_CODE)
set(PAIRS "if (setup.useStereoPairs)")
set(OUTPUT_PAIRS "if (setup.useStereoPairs && type == audioOutputType)")
string(REPLACE "${PAIRS}" "${OUTPUT_PAIRS}" SELECTOR_EDITED "${SELECTOR_CODE}")
if(NOT SELECTOR_EDITED STREQUAL SELECTOR_CODE)
    file(WRITE ${SELECTOR} "${SELECTOR_EDITED}")
endif()
string(FIND "${SELECTOR_EDITED}" "${OUTPUT_PAIRS}" FOUND)
if(FOUND EQUAL -1)
    message(FATAL_ERROR "JUCE has changed its audio settings, so inputs cannot be listed one by one")
endif()

if(BUILD_TESTING)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.16.1
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(Catch2)
    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
endif()
