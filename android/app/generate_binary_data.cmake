# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
#
# Fallback BinaryData generator — used when JUCE's BinaryDataBuilder is not available.
# Embeds asset files as C arrays in BinaryData.cpp / BinaryData.h.
# Called by android/app/CMakeLists.txt via cmake -P.

cmake_minimum_required(VERSION 3.22)

if(NOT DEFINED OUTPUT_DIR OR NOT DEFINED SOURCES)
    message(FATAL_ERROR "OUTPUT_DIR and SOURCES must be set")
endif()

# SOURCES is passed as a CMake list (semicolon-separated)
string(REPLACE ";" ";" source_list "${SOURCES}")

set(h_path   "${OUTPUT_DIR}/BinaryData.h")
set(cpp_path "${OUTPUT_DIR}/BinaryData.cpp")

# --- header -----------------------------------------------------------------
file(WRITE "${h_path}"
"// Auto-generated BinaryData — do not edit
#pragma once
#include <cstddef>
namespace BinaryData {
")

# --- source -----------------------------------------------------------------
file(WRITE "${cpp_path}"
"// Auto-generated BinaryData — do not edit
#include \"BinaryData.h\"
namespace BinaryData {
")

set(index 0)
foreach(src ${source_list})
    if(NOT EXISTS "${src}")
        message(WARNING "BinaryData: skipping missing file ${src}")
        continue()
    endif()
    get_filename_component(basename "${src}" NAME)
    # Sanitise name to match JUCE's BinaryData naming:
    # strip hyphens entirely, replace dots and other non-alphanumerics with underscore.
    string(REPLACE "-" "" varname "${basename}")
    string(REGEX REPLACE "[^A-Za-z0-9]" "_" varname "${varname}")

    file(READ "${src}" content HEX)
    string(LENGTH "${content}" hex_len)
    math(EXPR byte_len "${hex_len} / 2")

    # Split hex into comma-separated bytes
    set(bytes "")
    set(i 0)
    while(i LESS hex_len)
        string(SUBSTRING "${content}" ${i} 2 byte)
        if(bytes STREQUAL "")
            set(bytes "0x${byte}")
        else()
            set(bytes "${bytes},0x${byte}")
        endif()
        math(EXPR i "${i} + 2")
    endwhile()

    file(APPEND "${h_path}"
"extern const char ${varname}[];
extern const int  ${varname}Size;
")

    file(APPEND "${cpp_path}"
"const char ${varname}[] = { ${bytes}, 0 };
const int  ${varname}Size = ${byte_len};
")

    math(EXPR index "${index} + 1")
endforeach()

file(APPEND "${h_path}" "} // namespace BinaryData\n")
file(APPEND "${cpp_path}" "} // namespace BinaryData\n")

message(STATUS "BinaryData: generated ${index} asset(s) in ${OUTPUT_DIR}")
