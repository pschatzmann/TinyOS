# The desktop examples: Arduino sketches built with the Arduino-Emulator,
# shown in an SDL2 window (the mouse is the finger).
find_package(SDL2 REQUIRED)
find_package(Threads REQUIRED)

# The folder with the files of the examples: their SD card (SD_MMC of the
# Arduino-Emulator, see SD_MMC_ROOT; the environment variable SD_MMC_ROOT
# selects another one)
set(TINYOS_FILES "${CMAKE_BINARY_DIR}/tinyos-files" CACHE PATH "Storage folder (SD card) of the examples")
file(MAKE_DIRECTORY "${TINYOS_FILES}")
set(TINYOS_WIDTH 320 CACHE STRING "Width of the PDA display")
set(TINYOS_HEIGHT 480 CACHE STRING "Height of the PDA display")

# the libraries and switches of the optional apps
set(TINYOS_APP_LIBRARIES TinyOS arduino_lowpower SDL2::SDL2 Threads::Threads ${CMAKE_DL_LIBS})
set(TINYOS_APP_DEFINITIONS ARDUINO IS_DESKTOP TINYGPU_AUTO_NAMESPACE TINYMD_AUTO_NAMESPACE
    TINYOS_WITH_HID=0)  # the desktop: the mouse of the window is the finger
foreach(APP CALCULATOR EBOOK EMAIL TIME IMAGES MEDIA PHONE)
  if(TINYOS_WITH_${APP})
    list(APPEND TINYOS_APP_DEFINITIONS TINYOS_WITH_${APP}=1)
  else()
    list(APPEND TINYOS_APP_DEFINITIONS TINYOS_WITH_${APP}=0)
  endif()
endforeach()
foreach(TARGET_NAME TinyOS_Calculator TinyOS_EBook TinyOS_EMail TinyOS_Time TinyOS_Images TinyOS_Media TinyOS_Phone)
  if(TARGET ${TARGET_NAME})
    list(APPEND TINYOS_APP_LIBRARIES ${TARGET_NAME})
  endif()
endforeach()

# The players use MiniAudio (audio-tools' MiniAudioStream) for the sound on the
# desktop: the single header miniaudio.h is downloaded once.
if(TINYOS_WITH_MEDIA OR TINYOS_WITH_PHONE)
  set(MINIAUDIO_VERSION "0.11.22")
  set(MINIAUDIO_DIR "${CMAKE_BINARY_DIR}/miniaudio" CACHE PATH "Directory containing miniaudio.h")
  if(NOT EXISTS "${MINIAUDIO_DIR}/miniaudio.h")
    file(DOWNLOAD https://raw.githubusercontent.com/mackron/miniaudio/${MINIAUDIO_VERSION}/miniaudio.h
         "${MINIAUDIO_DIR}/miniaudio.h" STATUS MINIAUDIO_STATUS)
    list(GET MINIAUDIO_STATUS 0 MINIAUDIO_RC)
    if(NOT MINIAUDIO_RC EQUAL 0)
      message(FATAL_ERROR "Downloading miniaudio.h failed: ${MINIAUDIO_STATUS}")
    endif()
  endif()
  list(APPEND TINYOS_APP_LIBRARIES m)
endif()

# pda: the home screen with all apps
arduino_sketch(pda pda/pda.ino
  LIBRARIES ${TINYOS_APP_LIBRARIES}
  DEFINITIONS ${TINYOS_APP_DEFINITIONS} SD_MMC_ROOT="${TINYOS_FILES}"
              TINYOS_WIDTH=${TINYOS_WIDTH} TINYOS_HEIGHT=${TINYOS_HEIGHT}
              TINYOS_NTP_PORT=12123)  # ports below 1024 need privileges
# the apps are registered in several files (see pda/PdaApps.h: one translation unit is too large for the ESP32)
set(PDA_SOURCES pda/apps.cpp pda/time.cpp pda/media.cpp pda/h264.cpp pda/mpeg1.cpp pda/phone.cpp pda/hid.cpp)
target_sources(pda PRIVATE ${PDA_SOURCES})
# the warnings of the dependencies must not stop the build (arduino_sketch sets -Werror)
target_compile_options(pda PRIVATE -Wno-error)
target_compile_features(pda PRIVATE cxx_std_17)
if(TINYOS_WITH_MEDIA OR TINYOS_WITH_PHONE)
  target_include_directories(pda PRIVATE "${MINIAUDIO_DIR}")
endif()

# custom-app: registering own apps
arduino_sketch(custom-app custom-app/custom-app.ino
  LIBRARIES TinyOS SDL2::SDL2
  DEFINITIONS ARDUINO TINYGPU_AUTO_NAMESPACE TINYMD_AUTO_NAMESPACE SD_MMC_ROOT="${TINYOS_FILES}")
target_compile_options(custom-app PRIVATE -Wno-error)
target_compile_features(custom-app PRIVATE cxx_std_17)

# screenshots: every app of the PDA on a board in memory (no window)
# the source is optional: skip the target if tools/screenshots/ is not present
set(TINYOS_SCREENSHOTS_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../tools/screenshots/screenshots.cpp)
if(EXISTS ${TINYOS_SCREENSHOTS_SRC})
  add_executable(tinyos_screenshots ${TINYOS_SCREENSHOTS_SRC} ${PDA_SOURCES})
  target_include_directories(tinyos_screenshots PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/pda)
  target_link_libraries(tinyos_screenshots PRIVATE ${TINYOS_APP_LIBRARIES})
  # no sound device: the tool uses its own audio output,
  # and no network: no NTP queries
  target_compile_definitions(tinyos_screenshots PRIVATE ${TINYOS_APP_DEFINITIONS} TINYOS_NO_MINIAUDIO TINYOS_NO_NTP_QUERIES)
else()
  message(STATUS "TinyOS: tools/screenshots/screenshots.cpp not found, tinyos_screenshots is not built")
endif()
