# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
# The sound engines (engine/UPSTREAM.md): the Rhodes, reed, hybrid, modal and LA engines, and the MK8 effect chain. No dependencies,
# no fast math (key_voice.cpp refuses it).
#
# The Rhodes, reed and hybrid engines call themselves pmp::Engine. Each is built as its own static library with the namespace renamed by the
# preprocessor (-Dpmp=pmp_tines, ...), so their symbols cannot collide and the copied sources stay untouched; the plugin
# reaches them only through adapters/sound_engine.h. The effect chain keeps the name pmp.
option(TONEWERK_FLOAT "Single-precision real-time path of the engines (PMP_FLOAT)" OFF)

function(tonewerk_engine_options target)
  # SYSTEM: the plugin builds with JUCE's recommended warnings (-Wsign-conversion, -Wfloat-equal, ...), which the engines'
  # headers are not written for; their own repositories build them with -Wall -Wextra -Wpedantic
  set_target_properties(${target} PROPERTIES POSITION_INDEPENDENT_CODE ON SYSTEM ON)
  target_compile_features(${target} PUBLIC cxx_std_17)
  if(TONEWERK_FLOAT)
    target_compile_definitions(${target} PUBLIC PMP_FLOAT)
  endif()
  if(WIN32)
    target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)   # fopen, getenv
    target_compile_definitions(${target} PRIVATE _USE_MATH_DEFINES)         # M_PI (OpenPiano)
  endif()
  if(MSVC)
    target_compile_options(${target} PRIVATE /fp:precise /bigobj)
  else()
    target_compile_options(${target} PRIVATE -fno-fast-math $<$<NOT:$<CONFIG:Debug>>:-O2>)
    # x86-64 without AVX: the four-lane double vectors of key_voice.cpp are passed between inline functions with internal
    # linkage only, so the AVX calling convention note does not apply
    target_compile_options(${target} PRIVATE $<$<CXX_COMPILER_ID:Clang,AppleClang,GNU>:-Wno-psabi>)
  endif()
endfunction()

# --- the MK8 preamp and effect chain (namespace pmp) -----------------------------------------------------------------------
add_library(mk8fx STATIC fx/src/core/mk8_fx.cpp)
target_include_directories(mk8fx PUBLIC fx/src)
tonewerk_engine_options(mk8fx)

# --- the Rhodes engine ------------------------------------------------------------------------------------------------------
add_library(tines STATIC
  tines/src/core/params.cpp
  tines/src/core/tine_designer.cpp
  tines/src/core/key_voice.cpp
  tines/src/core/engine.cpp
  adapters/tines_engine.cpp)
target_include_directories(tines PRIVATE tines/src PUBLIC adapters)
target_compile_definitions(tines PRIVATE pmp=pmp_tines)
tonewerk_engine_options(tines)

# --- the reed engine: Wurlitzer and Pianet ---------------------------------------------------------------------------------
add_library(reeds STATIC
  reeds/src/core/params.cpp
  reeds/src/core/reed_designer.cpp
  reeds/src/core/key_voice.cpp
  reeds/src/core/engine.cpp
  adapters/reeds_engine.cpp)
target_include_directories(reeds PRIVATE reeds/src PUBLIC adapters)
target_compile_definitions(reeds PRIVATE pmp=pmp_reeds)
tonewerk_engine_options(reeds)

# --- the hybrid engine: its banks compiled in --------------------------------------------------------------------------------
# the hybrid engine embeds its banks as generated sources (30-110 MB of text each); ToneWerk keeps the images (hybrid/banks) and
# generates the same sources at build time with a small host tool
#
# When cross-compiling, pass -DTONEWERK_EMBED_BANK_EXECUTABLE=/path/to/host/tonewerk_embed_bank to skip building the tool
# for the target architecture and use a pre-built host binary instead.
if(DEFINED TONEWERK_EMBED_BANK_EXECUTABLE)
    add_executable(tonewerk_embed_bank IMPORTED GLOBAL)
    set_target_properties(tonewerk_embed_bank PROPERTIES IMPORTED_LOCATION "${TONEWERK_EMBED_BANK_EXECUTABLE}")
else()
    add_executable(tonewerk_embed_bank tools/embed_bank.cpp)
endif()
set(HYBRID_BANKS splendid:Splendid clav:Clav upright:Upright salamander:Salamander)
set(HYBRID_BANK_SOURCES)
foreach(entry ${HYBRID_BANKS})
  string(REPLACE ":" ";" parts "${entry}")
  list(GET parts 0 file)
  list(GET parts 1 name)
  string(TOLOWER "${name}" lower)
  set(image "${CMAKE_CURRENT_SOURCE_DIR}/hybrid/banks/${file}.bank")
  set(source "${CMAKE_CURRENT_BINARY_DIR}/hybrid/hybrid_${lower}_bank.cpp")
  add_custom_command(OUTPUT "${source}"
    COMMAND tonewerk_embed_bank "${image}" "core/hybrid_${lower}_bank.h" "kHybrid${name}Bank" "${source}"
    DEPENDS tonewerk_embed_bank "${image}"
    COMMENT "Embedding the hybrid bank ${file}.bank"
    VERBATIM)
  list(APPEND HYBRID_BANK_SOURCES "${source}")
endforeach()

# The bank arrays (up to 18 M elements) cost the compiler memory: 3.2 GB for the Salamander with clang. They compile one at a
# time (a Ninja job pool; other generators ignore it) and unoptimised: they only need to be laid out.
set_property(GLOBAL APPEND PROPERTY JOB_POOLS tonewerk_banks=1)
add_library(hybrid_banks OBJECT ${HYBRID_BANK_SOURCES})
target_include_directories(hybrid_banks PRIVATE hybrid/src)
target_compile_definitions(hybrid_banks PRIVATE pmp=pmp_hybrid)
tonewerk_engine_options(hybrid_banks)
set_target_properties(hybrid_banks PROPERTIES JOB_POOL_COMPILE tonewerk_banks)
if(MSVC)
  target_compile_options(hybrid_banks PRIVATE /Od)
else()
  target_compile_options(hybrid_banks PRIVATE -O0)
endif()

add_library(hybrid STATIC
  hybrid/src/core/params.cpp
  hybrid/src/core/engine.cpp
  hybrid/src/core/hybrid_bank.cpp
  hybrid/src/core/hybrid_player.cpp
  $<TARGET_OBJECTS:hybrid_banks>
  adapters/hybrid_engine.cpp)
target_include_directories(hybrid PRIVATE hybrid/src PUBLIC adapters)
target_compile_definitions(hybrid PRIVATE pmp=pmp_hybrid)
tonewerk_engine_options(hybrid)

# --- the OpenPiano modal synthesis engine -----------------------------------------------------------------------------------
add_library(modal STATIC
  modal/src/piano/ModalPiano.cpp
  modal/src/piano/StringModel.cpp
  modal/src/piano/ScaleDesign.cpp
  modal/src/piano/PianoInstrument.cpp
  modal/src/ParallelFor.cpp
  adapters/modal_engine.cpp)
target_include_directories(modal PRIVATE modal/src modal/include PUBLIC adapters)
# pmp=pmp_modal renames ToneWerk's pmp namespace only; openpiano's own namespace is unaffected
target_compile_definitions(modal PRIVATE pmp=pmp_modal)
tonewerk_engine_options(modal)
# ModalPiano.cpp is the hot path: its IIR string and board loops vectorise significantly
# better with relaxed float rules, matching OpenPiano's own build flags for this file.
# -fno-finite-math-only keeps NaN/Inf checks intact (InstrumentVoice::finite()).
if(NOT MSVC)
  set_source_files_properties(modal/src/piano/ModalPiano.cpp PROPERTIES
    COMPILE_OPTIONS "-O3;-ffast-math;-fno-finite-math-only")
endif()

# --- the LA piano: the voices of Donald D500 (headers) ------------------------------------------------------------------------
add_library(la STATIC adapters/la_engine.cpp)
target_include_directories(la PRIVATE la la/include PUBLIC adapters)
tonewerk_engine_options(la)
target_compile_features(la PRIVATE cxx_std_20)

# --- the interface the plugin uses -------------------------------------------------------------------------------------------
add_library(soundengines STATIC adapters/sound_engine.cpp)
target_include_directories(soundengines PUBLIC adapters)
target_link_libraries(soundengines PUBLIC tines reeds hybrid modal la)
tonewerk_engine_options(soundengines)
