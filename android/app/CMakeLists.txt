# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
#
# Android-specific CMake build for ToneWerk Standalone.
# Follows the Projucer pattern (add_library SHARED, explicit sources, Oboe subdirectory).
# Invoked by Gradle's externalNativeBuild — do not use directly with cmake -B.
#
# Prerequisites passed in by Gradle (app/build.gradle cmake arguments):
#   ANDROID_TOOLCHAIN, ANDROID_PLATFORM, ANDROID_STL, etc. (NDK toolchain)
#   JUCE_BUILD_CONFIGURATION  — DEBUG or RELEASE (set per product flavor)
#   TONEWERK_EMBED_BANK_EXECUTABLE — path to a host-built tonewerk_embed_bank binary

cmake_minimum_required(VERSION 3.22)
project(juce_jni_project)

set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../JUCE")
set(ENGINE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../engine")
set(SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../source")
set(ASSETS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../assets")
set(DEMO_DIR   "${CMAKE_CURRENT_SOURCE_DIR}/../../demo")

# ── Oboe (bundled inside JUCE) ──────────────────────────────────────────────
set(OBOE_DIR "${JUCE_DIR}/modules/juce_audio_devices/native/oboe")
add_subdirectory(${OBOE_DIR} ./oboe)

# ── CPU features (from NDK) ──────────────────────────────────────────────────
add_library(cpufeatures STATIC "${ANDROID_NDK}/sources/android/cpufeatures/cpu-features.c")
set_source_files_properties("${ANDROID_NDK}/sources/android/cpufeatures/cpu-features.c"
    PROPERTIES COMPILE_FLAGS "-Wno-sign-conversion -Wno-gnu-statement-expression")

# ── Global compile definitions ───────────────────────────────────────────────
add_definitions(
    -DJUCE_ANDROID=1
    -DJUCE_ANDROID_API_VERSION=24
    -DJUCE_ANDROID_GL_ES_VERSION_3_0=1
    -DJUCE_PUSH_NOTIFICATIONS=1
    -DJUCE_PUSH_NOTIFICATIONS_ACTIVITY="com/rmsl/juce/JuceActivity"
    -DJUCE_APP_VERSION="0.7.0"
    -DJUCE_APP_VERSION_HEX=0x70000
    # Module availability
    -DJUCE_MODULE_AVAILABLE_juce_audio_basics=1
    -DJUCE_MODULE_AVAILABLE_juce_audio_devices=1
    -DJUCE_MODULE_AVAILABLE_juce_audio_formats=1
    -DJUCE_MODULE_AVAILABLE_juce_audio_processors=1
    -DJUCE_MODULE_AVAILABLE_juce_audio_processors_headless=1
    -DJUCE_MODULE_AVAILABLE_juce_audio_utils=1
    -DJUCE_MODULE_AVAILABLE_juce_core=1
    -DJUCE_MODULE_AVAILABLE_juce_data_structures=1
    -DJUCE_MODULE_AVAILABLE_juce_dsp=1
    -DJUCE_MODULE_AVAILABLE_juce_events=1
    -DJUCE_MODULE_AVAILABLE_juce_graphics=1
    -DJUCE_MODULE_AVAILABLE_juce_gui_basics=1
    -DJUCE_MODULE_AVAILABLE_juce_gui_extra=1
    -DJUCE_MODULE_AVAILABLE_juce_audio_plugin_client=1
    # ToneWerk-specific JUCE settings (match root CMakeLists.txt)
    -DJUCE_WEB_BROWSER=0
    -DJUCE_USE_CURL=0
    -DJUCE_VST3_CAN_REPLACE_VST2=0
    -DJUCE_STANDALONE_APPLICATION=1
    # Disable formats not needed on Android (avoids linker errors from unused wrappers)
    -DJUCE_USE_FLAC=0
    -DJUCE_USE_OGGVORBIS=0
    -DJUCE_USE_OPUS=0
    # ToneWerk project info
    -DPRODUCT_NAME_WITHOUT_VERSION="ToneWerk"
    -DVERSION="0.7.0"
)

if(JUCE_BUILD_CONFIGURATION MATCHES "DEBUG")
    add_definitions(-DDEBUG=1 -D_DEBUG=1)
elseif(JUCE_BUILD_CONFIGURATION MATCHES "RELEASE")
    add_definitions(-DNDEBUG=1)
    if(NOT (ANDROID_ABI STREQUAL "mips" OR ANDROID_ABI STREQUAL "mips64"))
        set(CMAKE_C_FLAGS_RELEASE   "${CMAKE_C_FLAGS_RELEASE}   -flto")
        set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -flto")
        set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} -flto")
    endif()
else()
    message(FATAL_ERROR "JUCE_BUILD_CONFIGURATION must be DEBUG or RELEASE")
endif()

# ── Hybrid bank embedding tool ────────────────────────────────────────────────
# The tool must run on the build host (x86-64 Linux), not the Android target.
# CI pre-builds it and passes the path via TONEWERK_EMBED_BANK_EXECUTABLE.
if(DEFINED TONEWERK_EMBED_BANK_EXECUTABLE AND NOT TONEWERK_EMBED_BANK_EXECUTABLE STREQUAL "")
    add_executable(tonewerk_embed_bank IMPORTED GLOBAL)
    set_target_properties(tonewerk_embed_bank PROPERTIES
        IMPORTED_LOCATION "${TONEWERK_EMBED_BANK_EXECUTABLE}")
else()
    message(FATAL_ERROR
        "TONEWERK_EMBED_BANK_EXECUTABLE is not set. "
        "Build the tool for the host first:\n"
        "  cmake -B /tmp/host-tools -DCMAKE_BUILD_TYPE=Release <repo>\n"
        "  cmake --build /tmp/host-tools --target tonewerk_embed_bank\n"
        "Then pass -DTONEWERK_EMBED_BANK_EXECUTABLE=/tmp/host-tools/engine/tonewerk_embed_bank")
endif()

# ── Hybrid bank sources (generated at build time) ───────────────────────────
set(HYBRID_BANKS splendid:Splendid clav:Clav upright:Upright salamander:Salamander)
set(HYBRID_BANK_SOURCES)
foreach(entry ${HYBRID_BANKS})
    string(REPLACE ":" ";" parts "${entry}")
    list(GET parts 0 file)
    list(GET parts 1 name)
    string(TOLOWER "${name}" lower)
    set(image  "${ENGINE_DIR}/hybrid/banks/${file}.bank")
    set(source "${CMAKE_CURRENT_BINARY_DIR}/hybrid/hybrid_${lower}_bank.cpp")
    add_custom_command(OUTPUT "${source}"
        COMMAND tonewerk_embed_bank "${image}" "core/hybrid_${lower}_bank.h" "kHybrid${name}Bank" "${source}"
        DEPENDS tonewerk_embed_bank "${image}"
        COMMENT "Embedding hybrid bank ${file}.bank"
        VERBATIM)
    list(APPEND HYBRID_BANK_SOURCES "${source}")
endforeach()

# ── Binary data (assets embedded at build time via juce_add_binary_data) ─────
# On Android we use the JUCE BinaryData approach: generate a header+cpp pair
# from the asset files so they are embedded in the .so.
# We call the JUCE BinaryDataBuilder directly since we cannot use juce_add_binary_data()
# outside the JUCE CMake API. Instead we use a simple file-embedding approach via
# a small CMake script that mimics what Projucer generates.
set(BINARY_DATA_DIR "${CMAKE_CURRENT_BINARY_DIR}/BinaryData")
file(MAKE_DIRECTORY "${BINARY_DATA_DIR}")

set(BINARY_DATA_SOURCES
    "${ASSETS_DIR}/background.jpg"
    "${ASSETS_DIR}/fonts/Inter-Regular.ttf"
    "${ASSETS_DIR}/fonts/Inter-Medium.ttf"
    "${ASSETS_DIR}/fonts/Inter-SemiBold.ttf"
    "${DEMO_DIR}/ToneWerk-Demo.mid"
    "${DEMO_DIR}/ToneWerk-Blues.mid"
)

set(BINARY_DATA_H   "${BINARY_DATA_DIR}/BinaryData.h")
set(BINARY_DATA_CPP "${BINARY_DATA_DIR}/BinaryData.cpp")

# Generate BinaryData at configure time so BinaryData.h is available immediately
# for the force-included JuceHeader.h. The cmake -P script embeds assets as C arrays.
set(GENERATE_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/generate_binary_data.cmake")
execute_process(
    COMMAND ${CMAKE_COMMAND}
        -DOUTPUT_DIR=${BINARY_DATA_DIR}
        "-DSOURCES=${BINARY_DATA_SOURCES}"
        -P "${GENERATE_SCRIPT}"
    RESULT_VARIABLE _bd_result
)
if(NOT _bd_result EQUAL 0)
    message(FATAL_ERROR "BinaryData generation failed (exit code ${_bd_result})")
endif()
# Also regenerate at build time if assets change
add_custom_command(
    OUTPUT "${BINARY_DATA_H}" "${BINARY_DATA_CPP}"
    COMMAND ${CMAKE_COMMAND}
        -DOUTPUT_DIR=${BINARY_DATA_DIR}
        "-DSOURCES=${BINARY_DATA_SOURCES}"
        -P "${GENERATE_SCRIPT}"
    DEPENDS ${BINARY_DATA_SOURCES} "${GENERATE_SCRIPT}"
    COMMENT "Regenerating BinaryData"
    VERBATIM)

# ── Main shared library ───────────────────────────────────────────────────────
enable_language(ASM)

add_library(juce_jni SHARED

    # ── ToneWerk plugin source ──────────────────────────────────────────────
    "${SOURCE_DIR}/InstrumentVoice.cpp"
    "${SOURCE_DIR}/Limiter.cpp"
    "${SOURCE_DIR}/LookAndFeel.cpp"
    "${SOURCE_DIR}/MidiLearn.cpp"
    "${SOURCE_DIR}/MidiPlayer.cpp"
    "${SOURCE_DIR}/Parameters.cpp"
    "${SOURCE_DIR}/PluginEditor.cpp"
    "${SOURCE_DIR}/PluginProcessor.cpp"
    "${SOURCE_DIR}/PresetManager.cpp"
    "${SOURCE_DIR}/Resampler.cpp"
    "${SOURCE_DIR}/Reverb.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/jni_overlay.cpp"

    # ── Sound engines ──────────────────────────────────────────────────────
    # MK8 effect chain
    "${ENGINE_DIR}/fx/src/core/mk8_fx.cpp"
    # Rhodes engine
    "${ENGINE_DIR}/tines/src/core/params.cpp"
    "${ENGINE_DIR}/tines/src/core/tine_designer.cpp"
    "${ENGINE_DIR}/tines/src/core/key_voice.cpp"
    "${ENGINE_DIR}/tines/src/core/engine.cpp"
    "${ENGINE_DIR}/adapters/tines_engine.cpp"
    # Reed engine
    "${ENGINE_DIR}/reeds/src/core/params.cpp"
    "${ENGINE_DIR}/reeds/src/core/reed_designer.cpp"
    "${ENGINE_DIR}/reeds/src/core/key_voice.cpp"
    "${ENGINE_DIR}/reeds/src/core/engine.cpp"
    "${ENGINE_DIR}/adapters/reeds_engine.cpp"
    # Hybrid engine
    "${ENGINE_DIR}/hybrid/src/core/params.cpp"
    "${ENGINE_DIR}/hybrid/src/core/engine.cpp"
    "${ENGINE_DIR}/hybrid/src/core/hybrid_bank.cpp"
    "${ENGINE_DIR}/hybrid/src/core/hybrid_player.cpp"
    ${HYBRID_BANK_SOURCES}
    "${ENGINE_DIR}/adapters/hybrid_engine.cpp"
    # Modal engine
    "${ENGINE_DIR}/modal/src/piano/ModalPiano.cpp"
    "${ENGINE_DIR}/modal/src/piano/StringModel.cpp"
    "${ENGINE_DIR}/modal/src/piano/ScaleDesign.cpp"
    "${ENGINE_DIR}/modal/src/piano/PianoInstrument.cpp"
    "${ENGINE_DIR}/modal/src/ParallelFor.cpp"
    "${ENGINE_DIR}/adapters/modal_engine.cpp"
    # LA engine
    "${ENGINE_DIR}/adapters/la_engine.cpp"
    # Sound engine interface
    "${ENGINE_DIR}/adapters/sound_engine.cpp"

    # ── Binary data ────────────────────────────────────────────────────────
    "${BINARY_DATA_CPP}"

    # ── JUCE modules (unity builds) ────────────────────────────────────────
    "${JUCE_DIR}/modules/juce_core/juce_core.cpp"
    "${JUCE_DIR}/modules/juce_core/juce_core_CompilationTime.cpp"
    "${JUCE_DIR}/modules/juce_events/juce_events.cpp"
    "${JUCE_DIR}/modules/juce_data_structures/juce_data_structures.cpp"
    "${JUCE_DIR}/modules/juce_graphics/juce_graphics.cpp"
    "${JUCE_DIR}/modules/juce_graphics/juce_graphics_Harfbuzz.cpp"
    "${JUCE_DIR}/modules/juce_graphics/juce_graphics_libjpg_1.c"
    "${JUCE_DIR}/modules/juce_graphics/juce_graphics_libjpg_2.c"
    "${JUCE_DIR}/modules/juce_graphics/juce_graphics_libjpg_3.c"
    "${JUCE_DIR}/modules/juce_graphics/juce_graphics_libpng.c"
    "${JUCE_DIR}/modules/juce_graphics/juce_graphics_libwebp_dec.c"
    "${JUCE_DIR}/modules/juce_graphics/juce_graphics_libwebp_dsp_dec.c"
    "${JUCE_DIR}/modules/juce_graphics/juce_graphics_libwebp_dsp_enc.c"
    "${JUCE_DIR}/modules/juce_graphics/juce_graphics_libwebp_enc.c"
    "${JUCE_DIR}/modules/juce_graphics/juce_graphics_libwebp_utils.c"
    "${JUCE_DIR}/modules/juce_graphics/juce_graphics_libwebp_sharpyuv.c"
    "${JUCE_DIR}/modules/juce_graphics/juce_graphics_lunasvg.c"
    "${JUCE_DIR}/modules/juce_graphics/juce_graphics_Sheenbidi.c"
    "${JUCE_DIR}/modules/juce_gui_basics/juce_gui_basics.cpp"
    "${JUCE_DIR}/modules/juce_gui_basics/juce_gui_basics_2.cpp"
    "${JUCE_DIR}/modules/juce_gui_basics/juce_gui_basics_3.cpp"
    "${JUCE_DIR}/modules/juce_gui_basics/juce_gui_basics_4.cpp"
    "${JUCE_DIR}/modules/juce_gui_basics/juce_gui_basics_5.cpp"
    "${JUCE_DIR}/modules/juce_gui_extra/juce_gui_extra.cpp"
    "${JUCE_DIR}/modules/juce_audio_basics/juce_audio_basics.cpp"
    "${JUCE_DIR}/modules/juce_audio_devices/juce_audio_devices.cpp"
    "${JUCE_DIR}/modules/juce_audio_formats/juce_audio_formats.cpp"
    "${JUCE_DIR}/modules/juce_audio_processors/juce_audio_processors.cpp"
    "${JUCE_DIR}/modules/juce_audio_processors_headless/juce_audio_processors_headless.cpp"
    "${JUCE_DIR}/modules/juce_audio_utils/juce_audio_utils.cpp"
    "${JUCE_DIR}/modules/juce_dsp/juce_dsp.cpp"

    # ── JUCE Standalone plugin wrapper ─────────────────────────────────────
    "${JUCE_DIR}/modules/juce_audio_plugin_client/juce_audio_plugin_client_Standalone.cpp"
)

target_include_directories(juce_jni PRIVATE
    "${JUCE_DIR}/modules"
    "${ENGINE_DIR}/adapters"
    "${ENGINE_DIR}/fx/src"
    "${ENGINE_DIR}/la"
    "${ENGINE_DIR}/la/include"
    "${SOURCE_DIR}"
    "${BINARY_DATA_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}"   # for JuceHeader.h
    "${ANDROID_NDK}/sources/android/cpufeatures"
)


# JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED suppresses the "No global header file
# was included!" error from juce_TargetPlatform.h. In a standard JUCE CMake
# build this is set automatically; in this Projucer-style build we set it here.
#
# JucePlugin_* macros are normally generated by juce_add_plugin() into
# JucePluginDefines.h. We define them directly here for the Android build.
target_compile_definitions(juce_jni PRIVATE
    JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1

    # Plugin identity (must match main CMakeLists.txt juce_add_plugin call)
    JucePlugin_Name="ToneWerk"
    JucePlugin_Desc="ToneWerk"
    JucePlugin_Manufacturer="Michi71"
    JucePlugin_ManufacturerWebsite=""
    JucePlugin_ManufacturerEmail=""
    JucePlugin_ManufacturerCode=0x4d693731   # 'Mi71'
    JucePlugin_PluginCode=0x546e576b          # 'TnWk'
    JucePlugin_IsSynth=1
    JucePlugin_WantsMidiInput=1
    JucePlugin_ProducesMidiOutput=0
    JucePlugin_IsMidiEffect=0
    JucePlugin_EditorRequiresKeyboardFocus=0
    JucePlugin_VersionString="${APP_VERSION}"
    JucePlugin_VersionCode=0x70000
    JucePlugin_Build_VST=0
    JucePlugin_Build_VST3=0
    JucePlugin_Build_AU=0
    JucePlugin_Build_AUv3=0
    JucePlugin_Build_AAX=0
    JucePlugin_Build_Standalone=1
    JucePlugin_Build_Unity=0
    JucePlugin_Build_LV2=0
    JucePlugin_PreferredChannelConfigurations={0,2},{2,2}
    JucePlugin_AUMainType=0x61756d75          # kAudioUnitType_MusicDevice
    JucePlugin_AUExportPrefix=ToneWerkAU
    JucePlugin_AUExportPrefixQuoted="ToneWerkAU"
    JucePlugin_CFBundleIdentifier="com.michi71.ToneWerk"
    JucePlugin_VSTUniqueID=JucePlugin_PluginCode
    JucePlugin_VSTCategory=kPlugCategSynth
    JucePlugin_AAXIdentifier="com.michi71.ToneWerk"
    JucePlugin_AAXManufacturerCode=JucePlugin_ManufacturerCode
    JucePlugin_AAXProductId=JucePlugin_PluginCode
    JucePlugin_AAXCategory=0x101
    JucePlugin_AAXDisableBypass=0
    JucePlugin_AAXDisableMultiMono=0
)

# Engine namespace disambiguation + private include paths (matches engine/CMakeLists.txt)
# Both COMPILE_DEFINITIONS and INCLUDE_DIRECTORIES must be set in one call per file
# to avoid the second call silently dropping the first property.
set_source_files_properties(
    "${ENGINE_DIR}/adapters/tines_engine.cpp"
    "${ENGINE_DIR}/tines/src/core/params.cpp"
    "${ENGINE_DIR}/tines/src/core/tine_designer.cpp"
    "${ENGINE_DIR}/tines/src/core/key_voice.cpp"
    "${ENGINE_DIR}/tines/src/core/engine.cpp"
    PROPERTIES
        COMPILE_DEFINITIONS "pmp=pmp_tines"
        INCLUDE_DIRECTORIES "${ENGINE_DIR}/tines/src")

set_source_files_properties(
    "${ENGINE_DIR}/adapters/reeds_engine.cpp"
    "${ENGINE_DIR}/reeds/src/core/params.cpp"
    "${ENGINE_DIR}/reeds/src/core/reed_designer.cpp"
    "${ENGINE_DIR}/reeds/src/core/key_voice.cpp"
    "${ENGINE_DIR}/reeds/src/core/engine.cpp"
    PROPERTIES
        COMPILE_DEFINITIONS "pmp=pmp_reeds"
        INCLUDE_DIRECTORIES "${ENGINE_DIR}/reeds/src")

set_source_files_properties(
    "${ENGINE_DIR}/adapters/hybrid_engine.cpp"
    "${ENGINE_DIR}/hybrid/src/core/params.cpp"
    "${ENGINE_DIR}/hybrid/src/core/engine.cpp"
    "${ENGINE_DIR}/hybrid/src/core/hybrid_bank.cpp"
    "${ENGINE_DIR}/hybrid/src/core/hybrid_player.cpp"
    ${HYBRID_BANK_SOURCES}
    PROPERTIES
        COMPILE_DEFINITIONS "pmp=pmp_hybrid"
        INCLUDE_DIRECTORIES "${ENGINE_DIR}/hybrid/src")

set_source_files_properties(
    "${ENGINE_DIR}/adapters/modal_engine.cpp"
    "${ENGINE_DIR}/modal/src/piano/ModalPiano.cpp"
    "${ENGINE_DIR}/modal/src/piano/StringModel.cpp"
    "${ENGINE_DIR}/modal/src/piano/ScaleDesign.cpp"
    "${ENGINE_DIR}/modal/src/piano/PianoInstrument.cpp"
    "${ENGINE_DIR}/modal/src/ParallelFor.cpp"
    PROPERTIES
        COMPILE_DEFINITIONS "pmp=pmp_modal"
        INCLUDE_DIRECTORIES "${ENGINE_DIR}/modal/src;${ENGINE_DIR}/modal/include")

# No fast math (matches engine/CMakeLists.txt rule — key_voice.cpp refuses it)
set_source_files_properties(
    "${ENGINE_DIR}/tines/src/core/key_voice.cpp"
    "${ENGINE_DIR}/reeds/src/core/key_voice.cpp"
    PROPERTIES COMPILE_FLAGS "-fno-fast-math")

# ModalPiano hot path: fast math except finite-math-only (matches engine/CMakeLists.txt)
set_source_files_properties(
    "${ENGINE_DIR}/modal/src/piano/ModalPiano.cpp"
    PROPERTIES COMPILE_FLAGS "-O3 -ffast-math -fno-finite-math-only")

# Hybrid bank objects: unoptimised (they're just large data arrays)
foreach(src ${HYBRID_BANK_SOURCES})
    set_source_files_properties("${src}" PROPERTIES COMPILE_FLAGS "-O0")
endforeach()

target_compile_features(juce_jni PRIVATE cxx_std_20)

target_link_libraries(juce_jni
    android
    log
    oboe
    cpufeatures
    EGL
    GLESv3
    z)
