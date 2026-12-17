# PUMP3 (SWTD AUDIO) - the plugin (VST3, AU on the Mac, LV2 on Linux) and the standalone app, with JUCE 8.
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
# JUCE comes from GitHub (or -DPUMP3_JUCE_DIR=/path/to/JUCE). The version is the number in VERSION.
cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()
# Windows: build the MSVC runtime into the plugin (no MSVCP140.dll needed). Must be set before project(),
# and MSVC is not known yet there, so check WIN32. Otherwise hosts with an older runtime DLL fail to scan it.
if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" PUMP3_VERSION LIMIT_COUNT 1)
string(STRIP "${PUMP3_VERSION}" PUMP3_VERSION)
project(PUMP3 VERSION ${PUMP3_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(PUMP3_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
if(PUMP3_JUCE_DIR)
    add_subdirectory(${PUMP3_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

# PUMP3_LOCAL_TEST: the VST3 alone, without ALSA, JACK or the X extensions (a build machine without them)
set(PUMP3_FORMATS VST3 Standalone)
if(PUMP3_LOCAL_TEST)
    set(PUMP3_FORMATS VST3)
endif()
if(APPLE)
    list(APPEND PUMP3_FORMATS AU)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT PUMP3_LOCAL_TEST)
    list(APPEND PUMP3_FORMATS LV2)
endif()

juce_add_plugin(Pump3
    PRODUCT_NAME "PUMP3"
    COMPANY_NAME "SWTD AUDIO"
    BUNDLE_ID "com.swtdaudio.pump3"
    LV2URI "https://github.com/swtdr34mz-afk/PUMP3"
    PLUGIN_MANUFACTURER_CODE Swtd
    PLUGIN_CODE Pmp3
    FORMATS ${PUMP3_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Dynamics
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "PUMP3 listens to your kick on the audio input to pump your synths with it.")

juce_add_binary_data(Pump3Data SOURCES
    fonts/FiraSans-SemiBold.ttf
    fonts/FiraSans-Bold.ttf
    fonts/BarlowCondensed-Bold.ttf)

set(PUMP3_SOURCES
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/Presets.cpp
    src/ui/Panel.cpp
    src/ui/Render.cpp
    core/Pump.cpp
    swtd-remote/SwtdRemote.cpp)
target_sources(Pump3 PRIVATE ${PUMP3_SOURCES})
target_include_directories(Pump3 PRIVATE core src swtd-remote)

set(PUMP3_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
if(PUMP3_LOCAL_TEST)
    list(APPEND PUMP3_DEFS JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0)
endif()
target_compile_definitions(Pump3 PUBLIC ${PUMP3_DEFS})

# (the panel is GUI code: GCC needs ages to optimise it at -O3; -O2 is plenty for it, the pictures are made on all cores)
target_link_libraries(Pump3 PRIVATE
    Pump3Data
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(Pump3 PUBLIC juce::juce_recommended_lto_flags)
endif()

# a picture of the editor and the processor's self test, without a window (tools/snapshot.cpp): -DPUMP3_SNAPSHOT=ON
option(PUMP3_SNAPSHOT "build Pump3Shot, the editor's picture and the self test" OFF)
if(PUMP3_SNAPSHOT)
    juce_add_console_app(Pump3Shot PRODUCT_NAME "Pump3Shot")
    target_sources(Pump3Shot PRIVATE tools/snapshot.cpp ${PUMP3_SOURCES})
    target_include_directories(Pump3Shot PRIVATE core src swtd-remote)
    target_compile_definitions(Pump3Shot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Build_Standalone=0 JucePlugin_VersionString="${PUMP3_VERSION}" JucePlugin_Name="PUMP3"
        JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
    target_link_libraries(Pump3Shot PRIVATE Pump3Data juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
