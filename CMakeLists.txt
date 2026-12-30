cmake_minimum_required(VERSION 3.22)

cmake_policy(SET CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(TR256
    VERSION 0.1.0
    DESCRIPTION "TR-256 - gravador de fita multipista de 12 canais"
    LANGUAGES C CXX)

if(WIN32)
    enable_language(RC)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ---------------------------------------------------------------------------
# JUCE (vendored em third_party/JUCE; a junction aponta para a copia local)
# ---------------------------------------------------------------------------
set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE" CACHE PATH "Path to the JUCE source tree")

if(NOT EXISTS "${JUCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "JUCE was not found in '${JUCE_DIR}'.\n"
        "Fetch it with:\n"
        "  git clone --depth 1 --branch 9.0.7 https://github.com/juce-framework/JUCE.git third_party/JUCE")
endif()

add_subdirectory("${JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)

juce_add_gui_app(TR256
    PRODUCT_NAME "TR-256"
    COMPANY_NAME "Markov Audio"
    BUNDLE_ID "com.markovaudio.tr256"
    VERSION ${PROJECT_VERSION}
    NEEDS_CURL FALSE
    NEEDS_WEB_BROWSER FALSE)

juce_add_binary_data(TR256Data
    HEADER_NAME "TR256Data.h"
    NAMESPACE tr256::assets
    SOURCES
        assets/fonts/Rubik-Regular.ttf
        assets/fonts/Rubik-Medium.ttf
        assets/fonts/Rubik-SemiBold.ttf
        assets/fonts/DSEG7ClassicBold.ttf
        assets/transport-sounds/click-press.wav
        assets/transport-sounds/click-release.wav
        assets/transport-sounds/roll.wav
        assets/icon/tr256icon.png
        assets/ui3d/faceplate.png
        assets/ui3d/lyrics_panel.png
        assets/ui3d/fader.png
        assets/ui3d/rew_inactive.png
        assets/ui3d/rew_pressed.png
        assets/ui3d/rew_active.png
        assets/ui3d/stop_inactive.png
        assets/ui3d/stop_pressed.png
        assets/ui3d/stop_active.png
        assets/ui3d/play_inactive.png
        assets/ui3d/play_pressed.png
        assets/ui3d/play_active.png
        assets/ui3d/pause_inactive.png
        assets/ui3d/pause_pressed.png
        assets/ui3d/pause_active.png
        assets/ui3d/ffw_inactive.png
        assets/ui3d/ffw_pressed.png
        assets/ui3d/ffw_active.png
        assets/ui3d/rec_inactive.png
        assets/ui3d/rec_pressed.png
        assets/ui3d/rec_active.png
        assets/samples/piano.pack
        assets/samples/bass.pack
        assets/samples/kick.pack
        assets/samples/snare.pack
        assets/samples/hihat.pack
        assets/samples/toms.pack
        assets/samples/cymbals.pack)

juce_add_binary_data(TR256DataAnalog01
    HEADER_NAME "TR256DataAnalog01.h"
    NAMESPACE tr256::assets_analog01
    SOURCES
        assets/ui3d-Analog_01/faceplate.png
        assets/ui3d-Analog_01/areas_clique.svg
        assets/ui3d-Analog_01/lyrics_panel.png
        assets/ui3d-Analog_01/fader.png
        assets/ui3d-Analog_01/rew_inactive.png
        assets/ui3d-Analog_01/rew_pressed.png
        assets/ui3d-Analog_01/rew_active.png
        assets/ui3d-Analog_01/stop_inactive.png
        assets/ui3d-Analog_01/stop_pressed.png
        assets/ui3d-Analog_01/stop_active.png
        assets/ui3d-Analog_01/play_inactive.png
        assets/ui3d-Analog_01/play_pressed.png
        assets/ui3d-Analog_01/play_active.png
        assets/ui3d-Analog_01/pause_inactive.png
        assets/ui3d-Analog_01/pause_pressed.png
        assets/ui3d-Analog_01/pause_active.png
        assets/ui3d-Analog_01/ffw_inactive.png
        assets/ui3d-Analog_01/ffw_pressed.png
        assets/ui3d-Analog_01/ffw_active.png
        assets/ui3d-Analog_01/rec_inactive.png
        assets/ui3d-Analog_01/rec_pressed.png
        assets/ui3d-Analog_01/rec_active.png
        assets/ui3d-Analog_01/ch-rec-button/ch-rec-button_inactive.png
        assets/ui3d-Analog_01/ch-rec-button/ch-rec-button_pressed.png
        assets/ui3d-Analog_01/ch-rec-button/ch-rec-button_active.png
        assets/ui3d-Analog_01/ch-mute-button/ch-mute-button_inactive.png
        assets/ui3d-Analog_01/ch-mute-button/ch-mute-button_pressed.png
        assets/ui3d-Analog_01/ch-mute-button/ch-mute-button_active.png
        assets/ui3d-Analog_01/ch-solo-button/ch-solo-button_inactive.png
        assets/ui3d-Analog_01/ch-solo-button/ch-solo-button_pressed.png
        assets/ui3d-Analog_01/ch-solo-button/ch-solo-button_active.png
        assets/ui3d-Analog_01/Eq-in-button/Eq-in-button_inactive.png
        assets/ui3d-Analog_01/Eq-in-button/Eq-in-button_pressed.png
        assets/ui3d-Analog_01/Eq-in-button/Eq-in-button_active.png)

if(WIN32)
    # Embed every available Tape_XXXX.png animation frame as RCDATA
    # (default Light skin: id = 1000 + frame; Analog_01: id = 7000 + frame).
    file(GLOB TR256_TAPE_FRAMES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui3d/tape/Tape_*.png")
    list(SORT TR256_TAPE_FRAMES)
    file(GLOB TR256_TAPE_FRAMES_ANALOG CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui3d-Analog_01/tape/Tape_*.png")
    list(SORT TR256_TAPE_FRAMES_ANALOG)
    set(TR256_TAPE_RC "${CMAKE_CURRENT_BINARY_DIR}/tr256_tape_resources.rc")
    file(WRITE "${TR256_TAPE_RC}" "// Generated from assets/ui3d/tape and assets/ui3d-Analog_01/tape\n")
    foreach(frame_file IN LISTS TR256_TAPE_FRAMES)
        get_filename_component(frame_name "${frame_file}" NAME_WE)
        string(REGEX REPLACE "^Tape_0*" "" frame_number "${frame_name}")
        if(frame_number STREQUAL "")
            set(frame_number 0)
        endif()
        math(EXPR frame_id "1000 + ${frame_number}")
        file(APPEND "${TR256_TAPE_RC}" "${frame_id} RCDATA \"${frame_file}\"\n")
    endforeach()
    foreach(frame_file IN LISTS TR256_TAPE_FRAMES_ANALOG)
        get_filename_component(frame_name "${frame_file}" NAME_WE)
        string(REGEX REPLACE "^Tape_0*" "" frame_number "${frame_name}")
        if(frame_number STREQUAL "")
            set(frame_number 0)
        endif()
        math(EXPR frame_id "7000 + ${frame_number}")
        file(APPEND "${TR256_TAPE_RC}" "${frame_id} RCDATA \"${frame_file}\"\n")
    endforeach()

    # Analog_01 knob rotation sequences: 19 dedicated series x 100 frames,
    # RCDATA IDs 5000..6899 (index * 100 + frame - 1 + 5000).
    set(TR256_ANALOG_KNOB_SERIES
        knob-input knob-HPF knob-eq-hi knob-eq-mid knob-eq-low
        knob-comp knob-ch-reverb knob-ch-pan
        knob-reverb-level knob-reverb-time knob-reverb-pre-delay knob-reverb-tone
        knob-master-eq-hi knob-master-eq-mid knob-master-eq-low
        knob-master-comp knob-master-sat
        knob-master-gain-out knob-master-monitor-out)
    set(tr256_analog_series_index 0)
    foreach(knob_series IN LISTS TR256_ANALOG_KNOB_SERIES)
        file(GLOB knob_frame_files CONFIGURE_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui3d-Analog_01/knobs/${knob_series}/${knob_series}_*.png")
        list(SORT knob_frame_files)
        foreach(frame_file IN LISTS knob_frame_files)
            get_filename_component(frame_name "${frame_file}" NAME_WE)
            string(REGEX REPLACE "^.*_" "" frame_number "${frame_name}")
            string(REGEX REPLACE "^0*" "" frame_number "${frame_number}")
            if(frame_number STREQUAL "")
                set(frame_number 1)
            endif()
            math(EXPR frame_id "4999 + ${tr256_analog_series_index} * 100 + ${frame_number}")
            file(APPEND "${TR256_TAPE_RC}" "${frame_id} RCDATA \"${frame_file}\"\n")
        endforeach()
        math(EXPR tr256_analog_series_index "${tr256_analog_series_index} + 1")
    endforeach()

    # Analog_01 compressor LED meter: 30 frames, RCDATA IDs 6900..6929.
    file(GLOB TR256_ANALOG_COMP_METER_FRAMES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui3d-Analog_01/comp-meter/comp-meter_*.png")
    list(SORT TR256_ANALOG_COMP_METER_FRAMES)
    foreach(frame_file IN LISTS TR256_ANALOG_COMP_METER_FRAMES)
        get_filename_component(frame_name "${frame_file}" NAME_WE)
        string(REGEX REPLACE "^.*_" "" frame_number "${frame_name}")
        string(REGEX REPLACE "^0*" "" frame_number "${frame_number}")
        if(frame_number STREQUAL "")
            set(frame_number 1)
        endif()
        math(EXPR frame_id "6899 + ${frame_number}")
        file(APPEND "${TR256_TAPE_RC}" "${frame_id} RCDATA \"${frame_file}\"\n")
    endforeach()
endif()

set(TR256_SOURCES
    Source/Main.cpp
    Source/MainComponent.cpp
    Source/Audio/AmpPostFx.cpp
    Source/Audio/AmpSim.cpp
    Source/Audio/AudioEngine.cpp
    Source/Audio/ClipEditing.cpp
    Source/Audio/Exporter.cpp
    Source/Audio/Metronome.cpp
    Source/Audio/MixProcessor.cpp
    Source/Audio/ProjectState.cpp
    Source/Audio/SampledInstrument.cpp
    Source/Audio/StreamingRecorder.cpp
    Source/Audio/TrackAudio.cpp
    Source/Audio/Tuner.cpp
    Source/Audio/VirtualPiano.cpp
    Source/UI/AmpPanel.cpp
    Source/UI/DeckPanel.cpp
    Source/UI/ExportPanel.cpp
    Source/UI/LookAndFeel.cpp
    Source/UI/LyricsPanel.cpp
    Source/UI/MasterStrip.cpp
    Source/UI/ProjectsPanel.cpp
    Source/UI/ReverbPanel.cpp
    Source/UI/SettingsPanel.cpp
    Source/UI/Skin3D.cpp
    Source/UI/Theme.cpp
    Source/UI/Toolbar.cpp
    Source/UI/TrackStrip.cpp
    Source/UI/WaveformPanel.cpp
    Source/UI/Widgets.cpp)

target_sources(TR256 PRIVATE ${TR256_SOURCES})
if(WIN32)
    target_sources(TR256 PRIVATE assets/icon/TR256.rc "${TR256_TAPE_RC}")
endif()
target_include_directories(TR256 PRIVATE Source)

target_compile_features(TR256 PRIVATE cxx_std_17)

target_compile_definitions(TR256 PRIVATE
    TR256_VERSION="${PROJECT_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_REPORT_APP_USAGE=0
    JUCE_USE_WINRT_MIDI=0
    JUCE_ASIO=1)

target_link_libraries(TR256 PRIVATE
    TR256Data
    TR256DataAnalog01
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_utils
    juce::juce_gui_basics
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

if(WIN32)
    target_link_libraries(TR256 PRIVATE dwmapi)
endif()

if(MSVC)
    target_compile_options(TR256 PRIVATE /utf-8 /permissive- /Zc:__cplusplus)
    set_property(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" PROPERTY VS_STARTUP_PROJECT TR256)
endif()

set_target_properties(TR256 PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_BINARY_DIR}/bin")

add_custom_command(TARGET TR256 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
        "$<TARGET_FILE_DIR:TR256>/LICENSE"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
        "$<TARGET_FILE_DIR:TR256>/THIRD_PARTY_NOTICES.md"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/samples/CREDITS.txt"
        "$<TARGET_FILE_DIR:TR256>/THIRD_PARTY_CREDITS.txt"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/LICENSES"
        "$<TARGET_FILE_DIR:TR256>/LICENSES")
