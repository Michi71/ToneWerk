# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
# The sound engines (engine/UPSTREAM.md): the Rhodes, reed and hybrid engines, and the MK8 effect chain. No dependencies,
# no fast math (key_voice.cpp refuses it).
#
# All three engines call themselves pmp::Engine. Each is built as its own static library with the namespace renamed by the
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

# --- the hybrid engine: banks loaded from disk at runtime -------------------------------------------------------------------
# The .bank files (engine/hybrid/banks/) are memory-mapped at startup by hybrid_bank_loader.cpp, replacing the former
# generated C++ arrays (30–110 MB of text each). This keeps the binary small and cuts rebuild time significantly.
add_library(hybrid STATIC
  hybrid/src/core/params.cpp
  hybrid/src/core/engine.cpp
  hybrid/src/core/hybrid_bank.cpp
  hybrid/src/core/hybrid_player.cpp
  adapters/hybrid_bank_loader.cpp
  adapters/hybrid_engine.cpp)
target_include_directories(hybrid PRIVATE hybrid/src PUBLIC adapters)
target_compile_definitions(hybrid PRIVATE pmp=pmp_hybrid)
tonewerk_engine_options(hybrid)

# Copy the .bank files next to the Standalone binary so it finds them at ../banks/ relative to the executable.
# The Standalone lives in ToneWerk_artefacts/<config>/Standalone/; the banks go in its sibling banks/ directory.
set(HYBRID_BANK_FILES
  "${CMAKE_CURRENT_SOURCE_DIR}/hybrid/banks/splendid.bank"
  "${CMAKE_CURRENT_SOURCE_DIR}/hybrid/banks/clav.bank"
  "${CMAKE_CURRENT_SOURCE_DIR}/hybrid/banks/upright.bank"
  "${CMAKE_CURRENT_SOURCE_DIR}/hybrid/banks/salamander.bank")

# Determine the Standalone output directory (Pamplejuce/JUCE convention)
set(_BANKS_DEST "${CMAKE_BINARY_DIR}/ToneWerk_artefacts/$<CONFIG>/Standalone/banks")

foreach(_bank ${HYBRID_BANK_FILES})
  get_filename_component(_bank_name "${_bank}" NAME)
  add_custom_command(
    OUTPUT  "${_BANKS_DEST}/${_bank_name}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${_BANKS_DEST}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${_bank}" "${_BANKS_DEST}/${_bank_name}"
    DEPENDS "${_bank}"
    COMMENT "Copying hybrid bank ${_bank_name}"
    VERBATIM)
  list(APPEND _BANK_OUTPUTS "${_BANKS_DEST}/${_bank_name}")
endforeach()

add_custom_target(hybrid_banks_copy ALL DEPENDS ${_BANK_OUTPUTS})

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

# --- the interface the plugin uses -------------------------------------------------------------------------------------------
add_library(soundengines STATIC adapters/sound_engine.cpp)
target_include_directories(soundengines PUBLIC adapters)
target_link_libraries(soundengines PUBLIC tines reeds hybrid modal)
tonewerk_engine_options(soundengines)
