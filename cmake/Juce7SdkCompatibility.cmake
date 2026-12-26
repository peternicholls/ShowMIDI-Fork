# Opt-in compatibility for the JUCE 7 window snapshot API removed from newer SDKs.
if(NOT APPLE)
    message(FATAL_ERROR "SHOWMIDI_JUCE7_SDK_COMPAT is available on macOS only")
endif()
set(_windowing "${PATH_TO_JUCE}/modules/juce_gui_basics/native/juce_Windowing_mac.mm")
file(SHA256 "${_windowing}" _windowing_hash)
if(NOT _windowing_hash STREQUAL "d3974256ea23a25e066bb5ccb63caf4933c55104706b17a916352fbcbb29fd55")
    message(FATAL_ERROR "SHOWMIDI_JUCE7_SDK_COMPAT requires the unmodified JUCE 7.0.12 windowing source")
endif()
set(SHOWMIDI_JUCE_COMPAT_HEADER "${CMAKE_CURRENT_SOURCE_DIR}/Source/platform/Juce7WindowSnapshotCompat.h")
# JUCE bootstraps juceaide in a separate CMake process during configuration.
# Use a clean build directory when enabling the option.
set(_saved_cxxflags "$ENV{CXXFLAGS}")
set(ENV{CXXFLAGS} "${_saved_cxxflags} -include \"${SHOWMIDI_JUCE_COMPAT_HEADER}\"")
