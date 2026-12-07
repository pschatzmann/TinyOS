# Dependencies of TinyOS.
#
# Every library is declared with FetchContent under the same name the other
# pschatzmann libraries use for it (tinygpu, tinymaterialdesign, ...). The first
# declaration wins, so libraries that fetch their own copies (e.g.
# Arduino-TimeServices fetches TinyMaterialDesign) reuse the ones declared here and
# no target is defined twice.
#
# With TINYOS_USE_SIBLINGS (default ON) a checkout next to TinyOS (e.g.
# ../TinyGPU, the usual Arduino libraries folder) is used instead of a download.
# Each one can also be set explicitly with -DFETCHCONTENT_SOURCE_DIR_<NAME>=path.

include(FetchContent)
set(FETCHCONTENT_QUIET ON)

option(TINYOS_USE_SIBLINGS "Use the libraries next to TinyOS (../TinyGPU, ...) if present" ON)
get_filename_component(TINYOS_LIBRARIES_DIR "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

# tinyos_declare(<fetch name> <sibling folder> <git url> <tag>)
function(tinyos_declare NAME FOLDER URL TAG)
  string(TOUPPER "${NAME}" UPPER)
  if(TINYOS_USE_SIBLINGS AND NOT FETCHCONTENT_SOURCE_DIR_${UPPER}
     AND (EXISTS "${TINYOS_LIBRARIES_DIR}/${FOLDER}/CMakeLists.txt"
          OR EXISTS "${TINYOS_LIBRARIES_DIR}/${FOLDER}/library.properties"))
    set(FETCHCONTENT_SOURCE_DIR_${UPPER} "${TINYOS_LIBRARIES_DIR}/${FOLDER}" CACHE PATH "" FORCE)
    message(STATUS "TinyOS: ${FOLDER} from ${TINYOS_LIBRARIES_DIR}/${FOLDER}")
  endif()
  FetchContent_Declare(${NAME} GIT_REPOSITORY ${URL} GIT_TAG ${TAG})
endfunction()

# ---- the options of the dependencies: only their libraries, no tests or examples
set(TGPU_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(TMD_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(TMD_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(TINYFONTS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(TINYFONTS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(TINYJPEG_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(TINYJSON_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(TINYJSON_BUILD_BENCHMARKS OFF CACHE BOOL "" FORCE)
set(TINYCALC_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(TINYCALC_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(TINYCALC_BUILD_GUI OFF CACHE BOOL "" FORCE)
set(TINYMOBI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(TINYMOBI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(TINYEMAIL_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(TINYEMAIL_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(TINYEMAIL_BUILD_GUI OFF CACHE BOOL "" FORCE)
set(TINYEMAIL_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(TS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(TS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(TINYNTP_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(TINYNTP_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(TINYNTP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(FATFS_EXAMPES OFF CACHE BOOL "" FORCE)
set(FATFS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(FATFS_SANITIZE OFF CACHE BOOL "" FORCE)
set(ADD_ARDUINO_EMULATOR OFF CACHE BOOL "" FORCE)  # arduino-audio-tools: the emulator is added here
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

# ---- Arduino-Emulator: the Arduino API on the desktop. Pinned to the revision
# the other desktop builds (TinyEMail, TinyMaterialDesign) are tested with.
# TLS (WiFiClientSecure, with the header only TinyTLS) is needed by the e-mail app.
set(USE_HTTPS ${TINYOS_TLS} CACHE BOOL "" FORCE)
FetchContent_Declare(arduino_emulator
  GIT_REPOSITORY https://github.com/pschatzmann/Arduino-Emulator.git
  GIT_TAG 0410982)

tinyos_declare(tinygpu TinyGPU https://github.com/pschatzmann/TinyGPU.git main)
tinyos_declare(tinymaterialdesign TinyMaterialDesign https://github.com/pschatzmann/TinyMaterialDesign.git main)
tinyos_declare(tinyfonts TinyFonts https://github.com/pschatzmann/TinyFonts.git main)
tinyos_declare(tinyjson TinyJSON https://github.com/pschatzmann/TinyJSON.git main)
tinyos_declare(tinyjpeg TinyJPEG https://github.com/pschatzmann/TinyJPEG.git main)
tinyos_declare(tinympg TinyMPG https://github.com/pschatzmann/TinyMPG.git main)
tinyos_declare(tinyh264 TinyH264 https://github.com/pschatzmann/TinyH264.git main)
tinyos_declare(tinycalculator TinyCalculator https://github.com/pschatzmann/TinyCalculator.git main)
tinyos_declare(tinymobi TinyMobi https://github.com/pschatzmann/TinyMobi.git main)
tinyos_declare(tinyfatfs TinyFATFS https://github.com/pschatzmann/TinyFATFS.git main)
tinyos_declare(tinyemail TinyEMail https://github.com/pschatzmann/TinyEMail.git main)
tinyos_declare(arduino_helix codec-helix https://github.com/pschatzmann/codec-helix.git main)
tinyos_declare(arduino_audio_tools arduino-audio-tools https://github.com/pschatzmann/arduino-audio-tools.git main)
tinyos_declare(tinyntp TinyNTP https://github.com/pschatzmann/TinyNTP.git main)
tinyos_declare(arduino_timeservices Arduino-TimeServices https://github.com/pschatzmann/Arduino-TimeServices.git main)
tinyos_declare(arduino_lowpower arduino-lowpower https://github.com/pschatzmann/arduino-lowpower.git main)
tinyos_declare(tinysip TinySIP https://github.com/pschatzmann/TinySIP.git main)
tinyos_declare(tinymdns TinyMDNS https://github.com/pschatzmann/TinyMDNS.git main)
tinyos_declare(arduino_libgxx codec-g7xx https://github.com/pschatzmann/codec-g7xx.git main)

# The emulator first: TinyGPU's headers need the Arduino core headers.
# EXCLUDE_FROM_ALL keeps its install rules out of cmake --install.
FetchContent_GetProperties(arduino_emulator)
if(NOT arduino_emulator_POPULATED)
  FetchContent_Populate(arduino_emulator)
  add_subdirectory(${arduino_emulator_SOURCE_DIR} ${arduino_emulator_BINARY_DIR} EXCLUDE_FROM_ALL)
endif()

FetchContent_MakeAvailable(tinygpu tinymaterialdesign tinyfonts tinyjson)
# arduino-lowpower (power saving of the PDA; on the desktop a dummy): headers only, no CMakeLists.txt
FetchContent_MakeAvailable(arduino_lowpower)
if(NOT TARGET arduino_lowpower)
  add_library(arduino_lowpower INTERFACE)
  target_include_directories(arduino_lowpower INTERFACE ${arduino_lowpower_SOURCE_DIR}/src)
endif()

if(TINYOS_WITH_EBOOK OR TINYOS_WITH_EMAIL OR TINYOS_WITH_IMAGES OR TINYOS_WITH_MEDIA)
  FetchContent_MakeAvailable(tinyjpeg)
endif()
if(TINYOS_WITH_CALCULATOR)
  FetchContent_MakeAvailable(tinycalculator)
endif()
if(TINYOS_WITH_EBOOK)
  FetchContent_MakeAvailable(tinymobi)
endif()
if(TINYOS_WITH_EMAIL)
  FetchContent_MakeAvailable(tinyfatfs tinyemail)
endif()
if(TINYOS_WITH_MEDIA)
  FetchContent_MakeAvailable(arduino_audio_tools tinympg tinyh264)
endif()
if(TINYOS_WITH_TIME)
  FetchContent_MakeAvailable(tinyntp arduino_timeservices)
endif()
if(TINYOS_WITH_MEDIA)
  FetchContent_MakeAvailable(arduino_helix)
endif()
if(TINYOS_WITH_PHONE)
  FetchContent_MakeAvailable(arduino_audio_tools arduino_libgxx)
  # TinySIP and TinyMDNS: header only, only their sources (their own builds add
  # tests, a second emulator and a second arduino-audio-tools)
  foreach(DEP tinysip tinymdns)
    FetchContent_GetProperties(${DEP})
    if(NOT ${DEP}_POPULATED)
      FetchContent_Populate(${DEP})
    endif()
  endforeach()
endif()

# ---- workarounds for the desktop build ---------------------------------------------
# TinyTLS (USE_HTTPS) gathers entropy with analogRead(A0/A1) when ARDUINO is
# defined, but the emulator has no analog pin names.
if(TINYOS_TLS AND TARGET arduino_emulator)
  target_compile_definitions(arduino_emulator INTERFACE A0=0 A1=1)
endif()

# TinyEMail includes <TinyFontsGPU.h>, which the published TinyFonts does not
# have: a compatibility header provides it.
FetchContent_GetProperties(tinyfonts)
if(NOT EXISTS "${tinyfonts_SOURCE_DIR}/src/TinyFontsGPU.h")
  set(TINYOS_FONTS_COMPAT_DIR "${CMAKE_CURRENT_LIST_DIR}/compat")
endif()
