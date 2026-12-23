cmake_minimum_required(VERSION 3.22)

project(Seis
    VERSION 0.1.0
    DESCRIPTION "Seis - gravador de fita multipista de 6 pistas"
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

juce_add_gui_app(Seis
    PRODUCT_NAME "Seis"
    COMPANY_NAME "Markov Audio"
    BUNDLE_ID "com.markovaudio.seis"
    VERSION ${PROJECT_VERSION}
    NEEDS_CURL FALSE
    NEEDS_WEB_BROWSER FALSE)

juce_add_binary_data(SeisData
    HEADER_NAME "SeisData.h"
    NAMESPACE seis::assets
    SOURCES
        assets/fonts/Rubik-Regular.ttf
        assets/fonts/Rubik-Medium.ttf
        assets/fonts/Rubik-SemiBold.ttf
        assets/fonts/DigitalDisplay.ttf
        assets/transport-sounds/click-press.wav
        assets/transport-sounds/click-release.wav
        assets/icon/seisicon.png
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

juce_add_binary_data(SeisDataSsl
    HEADER_NAME "SeisDataSsl.h"
    NAMESPACE seis::assets_ssl
    SOURCES
        assets/ui3d-ssl/faceplate.png
        assets/ui3d-ssl/lyrics_panel.png
        assets/ui3d-ssl/fader.png
        assets/ui3d-ssl/rew_inactive.png
        assets/ui3d-ssl/rew_pressed.png
        assets/ui3d-ssl/rew_active.png
        assets/ui3d-ssl/stop_inactive.png
        assets/ui3d-ssl/stop_pressed.png
        assets/ui3d-ssl/stop_active.png
        assets/ui3d-ssl/play_inactive.png
        assets/ui3d-ssl/play_pressed.png
        assets/ui3d-ssl/play_active.png
        assets/ui3d-ssl/pause_inactive.png
        assets/ui3d-ssl/pause_pressed.png
        assets/ui3d-ssl/pause_active.png
        assets/ui3d-ssl/ffw_inactive.png
        assets/ui3d-ssl/ffw_pressed.png
        assets/ui3d-ssl/ffw_active.png
        assets/ui3d-ssl/rec_inactive.png
        assets/ui3d-ssl/rec_pressed.png
        assets/ui3d-ssl/rec_active.png)

juce_add_binary_data(SeisDataTeste
    HEADER_NAME "SeisDataTeste.h"
    NAMESPACE seis::assets_teste
    SOURCES
        assets/ui3d-teste/faceplate.png
        assets/ui3d-teste/lyrics_panel.png
        assets/ui3d-teste/fader.png
        assets/ui3d-teste/rew_inactive.png
        assets/ui3d-teste/rew_pressed.png
        assets/ui3d-teste/rew_active.png
        assets/ui3d-teste/stop_inactive.png
        assets/ui3d-teste/stop_pressed.png
        assets/ui3d-teste/stop_active.png
        assets/ui3d-teste/play_inactive.png
        assets/ui3d-teste/play_pressed.png
        assets/ui3d-teste/play_active.png
        assets/ui3d-teste/pause_inactive.png
        assets/ui3d-teste/pause_pressed.png
        assets/ui3d-teste/pause_active.png
        assets/ui3d-teste/ffw_inactive.png
        assets/ui3d-teste/ffw_pressed.png
        assets/ui3d-teste/ffw_active.png
        assets/ui3d-teste/rec_inactive.png
        assets/ui3d-teste/rec_pressed.png
        assets/ui3d-teste/rec_active.png)

if(WIN32)
    # Embed every available Tape_XXXX.png animation frame as RCDATA
    # (default skin: id = 1000 + frame; SSL skin: id = 2000 + frame).
    file(GLOB SEIS_TAPE_FRAMES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui3d/tape/Tape_*.png")
    list(SORT SEIS_TAPE_FRAMES)
    file(GLOB SEIS_TAPE_FRAMES_SSL CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui3d-ssl/tape/Tape_*.png")
    list(SORT SEIS_TAPE_FRAMES_SSL)
    file(GLOB SEIS_TAPE_FRAMES_TEST CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui3d-teste/tape/Tape_*.png")
    list(SORT SEIS_TAPE_FRAMES_TEST)
    set(SEIS_TAPE_RC "${CMAKE_CURRENT_BINARY_DIR}/seis_tape_resources.rc")
    file(WRITE "${SEIS_TAPE_RC}" "// Generated from assets/ui3d/tape and assets/ui3d-ssl/tape\n")
    foreach(frame_file IN LISTS SEIS_TAPE_FRAMES)
        get_filename_component(frame_name "${frame_file}" NAME_WE)
        string(REGEX REPLACE "^Tape_0*" "" frame_number "${frame_name}")
        if(frame_number STREQUAL "")
            set(frame_number 0)
        endif()
        math(EXPR frame_id "1000 + ${frame_number}")
        file(APPEND "${SEIS_TAPE_RC}" "${frame_id} RCDATA \"${frame_file}\"\n")
    endforeach()
    foreach(frame_file IN LISTS SEIS_TAPE_FRAMES_SSL)
        get_filename_component(frame_name "${frame_file}" NAME_WE)
        string(REGEX REPLACE "^Tape_0*" "" frame_number "${frame_name}")
        if(frame_number STREQUAL "")
            set(frame_number 0)
        endif()
        math(EXPR frame_id "2000 + ${frame_number}")
        file(APPEND "${SEIS_TAPE_RC}" "${frame_id} RCDATA \"${frame_file}\"\n")
    endforeach()
    foreach(frame_file IN LISTS SEIS_TAPE_FRAMES_TEST)
        get_filename_component(frame_name "${frame_file}" NAME_WE)
        string(REGEX REPLACE "^Tape_0*" "" frame_number "${frame_name}")
        if(frame_number STREQUAL "")
            set(frame_number 0)
        endif()
        math(EXPR frame_id "7000 + ${frame_number}")
        file(APPEND "${SEIS_TAPE_RC}" "${frame_id} RCDATA \"${frame_file}\"\n")
    endforeach()

    # SSL knob rotation sequences: 9 series x 100 frames, RCDATA IDs
    # 3000..3899 (seriesIndex * 100 + frame - 1).
    set(SEIS_SSL_KNOB_SERIES
        Knob-input Knob-HPF Knob-HIGH Knob-MID Knob-LOW
        Knob-COMP Knob-REVERB Knob-PAN Knob-Outros)
    set(seis_knob_series_index 0)
    foreach(knob_series IN LISTS SEIS_SSL_KNOB_SERIES)
        file(GLOB knob_frame_files CONFIGURE_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui3d-ssl/knobs/${knob_series}/${knob_series}_*.png")
        list(SORT knob_frame_files)
        foreach(frame_file IN LISTS knob_frame_files)
            get_filename_component(frame_name "${frame_file}" NAME_WE)
            string(REGEX REPLACE "^.*_" "" frame_number "${frame_name}")
            string(REGEX REPLACE "^0*" "" frame_number "${frame_number}")
            if(frame_number STREQUAL "")
                set(frame_number 1)
            endif()
            math(EXPR frame_id "2999 + ${seis_knob_series_index} * 100 + ${frame_number}")
            file(APPEND "${SEIS_TAPE_RC}" "${frame_id} RCDATA \"${frame_file}\"\n")
        endforeach()
        math(EXPR seis_knob_series_index "${seis_knob_series_index} + 1")
    endforeach()

    # SSL compressor LED meter: 30 frames, RCDATA IDs 4000..4029.
    file(GLOB SEIS_SSL_COMP_METER_FRAMES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui3d-ssl/comp-meter/comp-meter_*.png")
    list(SORT SEIS_SSL_COMP_METER_FRAMES)
    foreach(frame_file IN LISTS SEIS_SSL_COMP_METER_FRAMES)
        get_filename_component(frame_name "${frame_file}" NAME_WE)
        string(REGEX REPLACE "^.*_" "" frame_number "${frame_name}")
        string(REGEX REPLACE "^0*" "" frame_number "${frame_number}")
        if(frame_number STREQUAL "")
            set(frame_number 1)
        endif()
        math(EXPR frame_id "3999 + ${frame_number}")
        file(APPEND "${SEIS_TAPE_RC}" "${frame_id} RCDATA \"${frame_file}\"\n")
    endforeach()

    # Test export knob sequences: 17 dedicated series x 100 frames,
    # RCDATA IDs 5000..6699 (index * 100 + frame - 1 + 5000).
    set(SEIS_TESTE_KNOB_SERIES
        knob-input knob-HPF knob-eq-hi knob-eq-mid knob-eq-low
        knob-comp knob-ch-reverb knob-ch-pan
        knob-reverb-level knob-reverb-time knob-reverb-pre-delay knob-reverb-tone
        knob-master-eq-hi knob-rmaster-eq-mid knob-master-eq-low
        knob-master-com knob-master-sat)
    set(seis_teste_series_index 0)
    foreach(knob_series IN LISTS SEIS_TESTE_KNOB_SERIES)
        file(GLOB knob_frame_files CONFIGURE_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui3d-teste/knobs/${knob_series}/${knob_series}_*.png")
        list(SORT knob_frame_files)
        foreach(frame_file IN LISTS knob_frame_files)
            get_filename_component(frame_name "${frame_file}" NAME_WE)
            string(REGEX REPLACE "^.*_" "" frame_number "${frame_name}")
            string(REGEX REPLACE "^0*" "" frame_number "${frame_number}")
            if(frame_number STREQUAL "")
                set(frame_number 1)
            endif()
            math(EXPR frame_id "4999 + ${seis_teste_series_index} * 100 + ${frame_number}")
            file(APPEND "${SEIS_TAPE_RC}" "${frame_id} RCDATA \"${frame_file}\"\n")
        endforeach()
        math(EXPR seis_teste_series_index "${seis_teste_series_index} + 1")
    endforeach()

    # Test compressor LED meter: 30 frames, RCDATA IDs 6700..6729.
    file(GLOB SEIS_TESTE_COMP_METER_FRAMES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui3d-teste/comp-meter/comp-meter_*.png")
    list(SORT SEIS_TESTE_COMP_METER_FRAMES)
    foreach(frame_file IN LISTS SEIS_TESTE_COMP_METER_FRAMES)
        get_filename_component(frame_name "${frame_file}" NAME_WE)
        string(REGEX REPLACE "^.*_" "" frame_number "${frame_name}")
        string(REGEX REPLACE "^0*" "" frame_number "${frame_number}")
        if(frame_number STREQUAL "")
            set(frame_number 1)
        endif()
        math(EXPR frame_id "6699 + ${frame_number}")
        file(APPEND "${SEIS_TAPE_RC}" "${frame_id} RCDATA \"${frame_file}\"\n")
    endforeach()
endif()

set(SEIS_SOURCES
    Source/Main.cpp
    Source/MainComponent.cpp
    Source/Audio/AudioEngine.cpp
    Source/Audio/ClipEditing.cpp
    Source/Audio/Exporter.cpp
    Source/Audio/Metronome.cpp
    Source/Audio/MixProcessor.cpp
    Source/Audio/ProjectState.cpp
    Source/Audio/SampledInstrument.cpp
    Source/Audio/TrackAudio.cpp
    Source/Audio/VirtualPiano.cpp
    Source/UI/AudioSettingsWindow.cpp
    Source/UI/DeckPanel.cpp
    Source/UI/LookAndFeel.cpp
    Source/UI/LyricsPanel.cpp
    Source/UI/MasterStrip.cpp
    Source/UI/ProjectsPanel.cpp
    Source/UI/ReverbPanel.cpp
    Source/UI/Skin3D.cpp
    Source/UI/Theme.cpp
    Source/UI/Toolbar.cpp
    Source/UI/TrackStrip.cpp
    Source/UI/WaveformPanel.cpp
    Source/UI/Widgets.cpp)

target_sources(Seis PRIVATE ${SEIS_SOURCES})
if(WIN32)
    target_sources(Seis PRIVATE assets/icon/Seis.rc "${SEIS_TAPE_RC}")
endif()
target_include_directories(Seis PRIVATE Source)

target_compile_features(Seis PRIVATE cxx_std_17)

target_compile_definitions(Seis PRIVATE
    SEIS_VERSION="${PROJECT_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_REPORT_APP_USAGE=0
    JUCE_USE_WINRT_MIDI=0
    JUCE_ASIO=1)

target_link_libraries(Seis PRIVATE
    SeisData
    SeisDataSsl
    SeisDataTeste
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_utils
    juce::juce_gui_basics
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

if(WIN32)
    target_link_libraries(Seis PRIVATE dwmapi)
endif()

if(MSVC)
    target_compile_options(Seis PRIVATE /utf-8 /permissive- /Zc:__cplusplus)
    set_property(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" PROPERTY VS_STARTUP_PROJECT Seis)
endif()

set_target_properties(Seis PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_BINARY_DIR}/bin")
