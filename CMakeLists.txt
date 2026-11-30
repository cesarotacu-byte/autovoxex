cmake_minimum_required(VERSION 3.22)

# ---------------------------------------------------------------------------
#  AutoVoxEx  -  cadena vocal automatica para reggaeton / trap (VST3)
# ---------------------------------------------------------------------------

# Ajustes que deben ir ANTES de project()
if(MSVC)
    # Runtime estatico: el plugin no necesita instalar "Visual C++ Redistributable"
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if(APPLE)
    # Binario universal (Apple Silicon + Intel)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Arquitecturas de macOS")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Version minima de macOS")
endif()

project(AutoVoxEx VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- Opciones --------------------------------------------------------------
set(AUTOVOXEX_JUCE_TAG "8.0.17-security" CACHE STRING "Version (tag) de JUCE que se descarga")
set(AUTOVOXEX_JUCE_PATH "" CACHE PATH "Carpeta local de JUCE (si se indica, no se descarga nada)")
option(AUTOVOXEX_COPY_AFTER_BUILD "Copiar el VST3 a la carpeta de plugins del sistema al compilar" OFF)
option(AUTOVOXEX_BUILD_TESTS "Compilar los tests del motor DSP (no necesitan JUCE)" OFF)
option(AUTOVOXEX_DEMO "Compilar la version DEMO (prueba gratuita de 3 dias)" OFF)

# >>> CAMBIA ESTE ENLACE por el de tu tienda: es el que sale en el boton "Comprar" al acabar la demo <<<
set(AUTOVOXEX_BUY_URL "https://tu-tienda.example" CACHE STRING "Enlace de compra que se muestra al terminar la demo")

if(AUTOVOXEX_DEMO)
    set(AVX_PRODUCT_NAME "AutoVoxEx Demo")
    set(AVX_PLUGIN_CODE  "Avxd")      # codigo distinto: demo y completo pueden convivir instalados
else()
    set(AVX_PRODUCT_NAME "AutoVoxEx")
    set(AVX_PLUGIN_CODE  "Avx1")
endif()

# --- Tests DSP (sin JUCE) --------------------------------------------------
if(AUTOVOXEX_BUILD_TESTS)
    add_executable(AutoVoxExDspTests Tests/dsp_tests.cpp)
    target_include_directories(AutoVoxExDspTests PRIVATE Source)
    target_compile_features(AutoVoxExDspTests PRIVATE cxx_std_17)
    if(NOT MSVC)
        target_compile_options(AutoVoxExDspTests PRIVATE -O2 -Wall -Wextra)
    endif()
endif()

# --- JUCE ------------------------------------------------------------------
if(AUTOVOXEX_JUCE_PATH)
    add_subdirectory("${AUTOVOXEX_JUCE_PATH}" juce_build)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${AUTOVOXEX_JUCE_TAG}
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# --- Plugin ----------------------------------------------------------------
juce_add_plugin(AutoVoxEx
    COMPANY_NAME                AutoVoxEx
    PRODUCT_NAME                "${AVX_PRODUCT_NAME}"
    PLUGIN_MANUFACTURER_CODE    Avxe
    PLUGIN_CODE                 ${AVX_PLUGIN_CODE}
    FORMATS                     VST3
    VST3_CATEGORIES             Fx
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     ${AUTOVOXEX_COPY_AFTER_BUILD}
    DESCRIPTION                 "Cadena vocal automatica para reggaeton y trap")

target_sources(AutoVoxEx PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/Shared.h
    Source/Trial.h
    Source/DSP/Effects.h
    Source/DSP/PitchCorrector.h)

target_include_directories(AutoVoxEx PRIVATE Source)

target_compile_definitions(AutoVoxEx PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_compile_definitions(AutoVoxEx PRIVATE AUTOVOXEX_BUY_URL="${AUTOVOXEX_BUY_URL}")
if(AUTOVOXEX_DEMO)
    target_compile_definitions(AutoVoxEx PRIVATE AUTOVOXEX_DEMO=1)
endif()

if(MSVC)
    # Los textos de la interfaz llevan acentos: el codigo fuente es UTF-8
    target_compile_options(AutoVoxEx PRIVATE /utf-8)
endif()

target_link_libraries(AutoVoxEx
    PRIVATE
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
