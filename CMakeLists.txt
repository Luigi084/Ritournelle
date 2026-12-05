cmake_minimum_required(VERSION 3.25)
project(Ritournelle VERSION 0.0.1 LANGUAGES C CXX)
# Label shown to the user (title, About, installer, file names). Raise both lines for each release.
set(RITOURNELLE_VERSION_LABEL "alpha 0.01")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 99)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(MSVC)
    # Sources in UTF-8 (accents in comments, translations): without /utf-8, MSVC reads them as Windows-1252.
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/utf-8>)
endif()
if(WIN32)
    enable_language(RC)
endif()

# For a build without any MIDI system (continuous integration of the device layer only).
option(RITOURNELLE_DUMMY_MIDI "Build RtMidi without any MIDI system (tests only)" OFF)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Network Test)
find_package(Threads REQUIRED)

# --- Third-party code kept in the repository (see THIRD_PARTY.md) ---
# labsupport (BSD-2-Clause): the protocol of the MiniLab 3 and of the KeyLab family (display, lights, controls).
file(GLOB LABSUPPORT_SOURCES CONFIGURE_DEPENDS third_party/labsupport/src/*.c)
add_library(labsupport STATIC ${LABSUPPORT_SOURCES})
target_include_directories(labsupport PUBLIC third_party/labsupport/include PRIVATE third_party/labsupport/src)
set_target_properties(labsupport PROPERTIES C_STANDARD 99 POSITION_INDEPENDENT_CODE ON)

# RtMidi 6.0.0 (MIT-like): MIDI ports on Linux (ALSA), macOS (CoreMIDI) and Windows (Windows MM).
add_library(rtmidi STATIC third_party/rtmidi/RtMidi.cpp third_party/rtmidi/RtMidi.h)
target_include_directories(rtmidi PUBLIC third_party/rtmidi)
# Port names as the system gives them (no number added by RtMidi): src/device/MidiPorts.cpp reads them.
target_compile_definitions(rtmidi PUBLIC RTMIDI_DO_NOT_ENSURE_UNIQUE_PORTNAMES)
if(RITOURNELLE_DUMMY_MIDI)
    target_compile_definitions(rtmidi PUBLIC __RTMIDI_DUMMY__)
elseif(WIN32)
    target_compile_definitions(rtmidi PUBLIC __WINDOWS_MM__)
    target_link_libraries(rtmidi PUBLIC winmm)
elseif(APPLE)
    target_compile_definitions(rtmidi PUBLIC __MACOSX_CORE__)
    target_link_libraries(rtmidi PUBLIC "-framework CoreMIDI" "-framework CoreAudio" "-framework CoreFoundation")
else()
    find_package(ALSA REQUIRED)
    target_compile_definitions(rtmidi PUBLIC __LINUX_ALSA__)
    target_link_libraries(rtmidi PUBLIC ALSA::ALSA Threads::Threads)
endif()

# --- Device layer without Qt: port names, identity, display text (tested without a device) ---
add_library(rt_device_core STATIC
    src/device/MidiPorts.cpp src/device/MidiPorts.h
    src/device/Identity.cpp src/device/Identity.h
    src/device/OledText.cpp src/device/OledText.h)
target_include_directories(rt_device_core PUBLIC src)
target_link_libraries(rt_device_core PUBLIC labsupport)

# --- Core (Qt Core, no GUI): version, updates, languages ---
configure_file(src/core/Version.h.in ${CMAKE_BINARY_DIR}/generated/core/Version.h @ONLY)
add_library(rt_core STATIC
    src/core/UpdateInfo.cpp src/core/UpdateInfo.h
    src/core/Languages.cpp src/core/Languages.h
    src/core/TsTranslator.cpp src/core/TsTranslator.h)
target_include_directories(rt_core PUBLIC src ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(rt_core PUBLIC Qt6::Core)

# --- The MiniLab seen by the application (Qt Core + RtMidi) ---
add_library(rt_device STATIC src/device/MiniLabDevice.cpp src/device/MiniLabDevice.h)
target_link_libraries(rt_device PUBLIC rt_device_core rtmidi Qt6::Core Qt6::Gui)

# --- Application ---
add_executable(ritournelle WIN32 MACOSX_BUNDLE
    src/main.cpp
    src/ui/MainWindow.cpp src/ui/MainWindow.h
    src/ui/SurfaceView.cpp src/ui/SurfaceView.h
    src/ui/DiagnosticDialog.cpp src/ui/DiagnosticDialog.h
    src/ui/Dialogs.cpp src/ui/Dialogs.h
    src/ui/Translation.cpp src/ui/Translation.h
    src/ui/Updater.cpp src/ui/Updater.h
    src/resources/resources.qrc)
if(WIN32)
    set(RC_ICON "${CMAKE_SOURCE_DIR}/src/resources/icons/ritournelle.ico")
    configure_file(src/resources/ritournelle.rc.in ${CMAKE_BINARY_DIR}/generated/ritournelle.rc @ONLY)
    target_sources(ritournelle PRIVATE ${CMAKE_BINARY_DIR}/generated/ritournelle.rc)
    target_compile_definitions(ritournelle PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
if(APPLE)
    # macOS: "Ritournelle.app" (icon, version, identifier, Retina display, languages).
    set(RITOURNELLE_ICNS ${CMAKE_SOURCE_DIR}/src/resources/icons/ritournelle.icns)
    target_sources(ritournelle PRIVATE ${RITOURNELLE_ICNS})
    set_source_files_properties(${RITOURNELLE_ICNS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(ritournelle PROPERTIES
        OUTPUT_NAME Ritournelle
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/cmake/MacOSXBundleInfo.plist.in
        MACOSX_BUNDLE_BUNDLE_NAME Ritournelle
        MACOSX_BUNDLE_GUI_IDENTIFIER io.github.luigi084.ritournelle
        MACOSX_BUNDLE_ICON_FILE ritournelle.icns
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_INFO_STRING "Ritournelle ${RITOURNELLE_VERSION_LABEL}"
        MACOSX_BUNDLE_COPYRIGHT "GPL-3.0-or-later - Luigi Laplace and contributors")
endif()
target_link_libraries(ritournelle PRIVATE rt_core rt_device Qt6::Widgets Qt6::Network)

# Windows: the Qt display plugin next to the executable, so that it starts from the build folder.
if(WIN32)
    add_custom_command(TARGET ritournelle POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ritournelle>/platforms"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:Qt6::QWindowsIntegrationPlugin>"
                "$<TARGET_FILE_DIR:ritournelle>/platforms/")
endif()

# --- Tests ---
enable_testing()
add_executable(test_device_core tests/test_device_core.cpp)
target_link_libraries(test_device_core PRIVATE rt_device_core)
add_test(NAME test_device_core COMMAND test_device_core)

add_executable(test_update tests/test_update.cpp)
target_link_libraries(test_update PRIVATE rt_core Qt6::Test)
add_test(NAME test_update COMMAND test_update)

add_executable(test_i18n tests/test_i18n.cpp ${CMAKE_SOURCE_DIR}/src/resources/resources.qrc)
target_link_libraries(test_i18n PRIVATE rt_core Qt6::Test)
add_test(NAME test_i18n COMMAND test_i18n)

# labsupport's own test vectors (every byte of every message, checked against the device's measurements).
add_executable(test_labsupport third_party/labsupport/tests/test_labsupport.c)
target_link_libraries(test_labsupport PRIVATE labsupport)
target_include_directories(test_labsupport PRIVATE third_party/labsupport/src)
add_test(NAME test_labsupport COMMAND test_labsupport ${CMAKE_SOURCE_DIR}/third_party/labsupport/tests/vectors.txt)
add_test(NAME test_labsupport_transport COMMAND test_labsupport ${CMAKE_SOURCE_DIR}/third_party/labsupport/tests/vectors_transport.txt)

# Translations in step with the code (no placeholder lost): needs Python 3, skipped without it.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME translations COMMAND Python3::Interpreter ${CMAKE_SOURCE_DIR}/tools/i18n/ts_tool.py check)
endif()
