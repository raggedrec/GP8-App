# Writes the circuit files into a C++ header, so the app solves exactly the text ngspice reads.
# Run as: cmake -DOUT=... -DDIR=... -P EmbedCircuits.cmake
set(files models.lib input_amp.cir overdrive_turbo_on.cir overdrive_turbo_off.cir overdrive_tone.cir send.cir)
set(names kModels kInputAmp kOverdriveTurboOn kOverdriveTurboOff kOverdriveTone kSend)

set(text "// Generated from circuits/. Do not edit.\n#pragma once\n#include <string_view>\n\nnamespace circuits {\n")
foreach(file name IN ZIP_LISTS files names)
    file(READ ${DIR}/${file} body)
    string(APPEND text "inline constexpr std::string_view ${name} = R\"cir(${body})cir\";\n")
endforeach()
string(APPEND text "}\n")
file(WRITE ${OUT} "${text}")
