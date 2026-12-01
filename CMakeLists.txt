cmake_minimum_required(VERSION 3.16)

project(TinyOS VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(_tinyos_top_level OFF)
if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
  set(_tinyos_top_level ON)
endif()

option(TINYOS_BUILD_EXAMPLES "Build the desktop examples (needs SDL2)" ${_tinyos_top_level})
option(TINYOS_BUILD_TESTS "Build the unit tests" ${_tinyos_top_level})
# The optional apps of the demo and the libraries they need
option(TINYOS_WITH_CALCULATOR "Calculator app (TinyCalculator)" ON)
option(TINYOS_WITH_EBOOK "E-book reader app (TinyMobi, TinyJPEG)" ON)
option(TINYOS_WITH_EMAIL "E-mail app (TinyEMail, TinyFATFS, TinyJPEG)" ON)
option(TINYOS_WITH_TIME "Time services app (Arduino-TimeServices, TinyNTP)" ON)
option(TINYOS_WITH_IMAGES "Image viewer app (TinyJPEG)" ON)
option(TINYOS_WITH_MEDIA "Media player app (arduino-audio-tools, codec-helix, TinyJPEG, TinyMPG, TinyH264)" ON)
option(TINYOS_TLS "Arduino-Emulator with TLS (WiFiClientSecure), needed to fetch e-mails" ON)

include(cmake/Dependencies.cmake)

if(TINYOS_BUILD_TESTS)
  enable_testing()
endif()

# ---- the header only library --------------------------------------------------------
add_library(TinyOS INTERFACE)
add_library(TinyOS::TinyOS ALIAS TinyOS)
target_include_directories(TinyOS INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(TinyOS INTERFACE TinyMaterialDesign TinyFonts TinyJSON arduino_emulator)
target_compile_features(TinyOS INTERFACE cxx_std_17)

# The optional apps: one INTERFACE target each, with the libraries the app needs
if(TINYOS_WITH_CALCULATOR)
  add_library(TinyOS_Calculator INTERFACE)
  target_link_libraries(TinyOS_Calculator INTERFACE TinyOS TinyCalculator)
endif()
if(TINYOS_WITH_EBOOK)
  add_library(TinyOS_EBook INTERFACE)
  target_link_libraries(TinyOS_EBook INTERFACE TinyOS TinyMobi TinyJPEG)
endif()
if(TINYOS_WITH_IMAGES)
  add_library(TinyOS_Images INTERFACE)
  target_link_libraries(TinyOS_Images INTERFACE TinyOS TinyJPEG)
endif()
if(TINYOS_WITH_EMAIL)
  add_library(TinyOS_EMail INTERFACE)
  target_link_libraries(TinyOS_EMail INTERFACE TinyOS TinyEMail arduino_fatfs TinyJPEG)
  if(TINYOS_FONTS_COMPAT_DIR)
    target_include_directories(TinyOS_EMail INTERFACE ${TINYOS_FONTS_COMPAT_DIR})
  endif()
endif()
if(TINYOS_WITH_MEDIA)
  add_library(TinyOS_Media INTERFACE)
  target_link_libraries(TinyOS_Media INTERFACE TinyOS arduino-audio-tools arduino_helix TinyJPEG TinyMPG TinyH264)
  # the audio-tools headers use the Arduino API of the emulator on the desktop
  target_compile_definitions(TinyOS_Media INTERFACE ARDUINO IS_DESKTOP)
endif()
if(TINYOS_WITH_TIME)
  add_library(TinyOS_Time INTERFACE)
  target_link_libraries(TinyOS_Time INTERFACE TinyOS Arduino-TimeServices)
endif()

if(TINYOS_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif()

if(TINYOS_BUILD_TESTS)
  add_subdirectory(tests)
  if(TINYOS_BUILD_EXAMPLES)
    # every app of the PDA example on a board in memory
    add_test(NAME tinyos.screenshots COMMAND tinyos_screenshots WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    set_tests_properties(tinyos.screenshots PROPERTIES ENVIRONMENT "TINYOS_SCREENSHOTS=${CMAKE_BINARY_DIR}/screenshots")
  endif()
endif()
