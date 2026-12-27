cmake_minimum_required (VERSION 3.22)
project (ciperki VERSION 0.7.0 LANGUAGES C CXX)
set (CMAKE_CXX_STANDARD 20)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
# no Visual C++ redistributable needed on the machine that runs the plugin
set (CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Point CIPERKI_JUCE at a local copy of JUCE to skip the download
if (CIPERKI_JUCE)
    add_subdirectory ("${CIPERKI_JUCE}" juce)
else ()
    include (FetchContent)
    FetchContent_Declare (juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable (juce)
endif ()

set (formats VST3)
if (CIPERKI_STANDALONE)
    list (APPEND formats Standalone)
endif ()

juce_add_plugin (ciperki
    PRODUCT_NAME "ciperki"
    COMPANY_NAME "kiwkiwers"
    BUNDLE_ID "com.kiwkiwers.ciperki"
    PLUGIN_MANUFACTURER_CODE Kiwk
    PLUGIN_CODE Cprk
    FORMATS ${formats}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES Instrument Drum Synth
    NEEDS_WEB_BROWSER TRUE
    NEEDS_WEBVIEW2 TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data (ciperki_data NAMESPACE data SOURCES
    ui/index.html ui/model.js ui/host.js ui/rhythms.js ui/pattern.js ui/engine.js ui/host-grotesk-400.woff2 ui/host-grotesk-500.woff2 plugin/default.json plugin/default.bin)

target_sources (ciperki PRIVATE plugin/Processor.cpp plugin/Editor.cpp plugin/HostKeys.cpp plugin/Library.cpp)
target_include_directories (ciperki PRIVATE engine)
target_compile_definitions (ciperki PUBLIC
    JUCE_WEB_BROWSER=1 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1 JUCE_MODAL_LOOPS_PERMITTED=0)
target_link_libraries (ciperki PRIVATE ciperki_data juce::juce_audio_utils juce::juce_gui_extra
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if (MSVC)
    target_compile_options (ciperki PRIVATE /fp:fast /bigobj)
else ()
    target_compile_options (ciperki PRIVATE -ffast-math)
endif ()

if (CIPERKI_SPEED)
    add_executable (ciperki_speed engine/tests/speed.cpp)
    if (MSVC)
        target_compile_options (ciperki_speed PRIVATE /fp:fast)
    else ()
        target_compile_options (ciperki_speed PRIVATE -ffast-math)
    endif ()
endif ()

if (CIPERKI_TESTS)
    add_executable (ciperki_state plugin/tests/state.cpp)
    target_include_directories (ciperki_state PRIVATE $<TARGET_PROPERTY:ciperki,INCLUDE_DIRECTORIES>)
    target_compile_definitions (ciperki_state PRIVATE $<TARGET_PROPERTY:ciperki,COMPILE_DEFINITIONS>)
    target_link_libraries (ciperki_state PRIVATE ciperki)
endif ()
