get_filename_component(MEDNAFEN_ROOT
        "${CMAKE_CURRENT_LIST_DIR}/../../../../../../"
        ABSOLUTE)
set(MEDNAFEN_SOURCE_DIR "${MEDNAFEN_ROOT}/src")
set(MEDNAFEN_AUTOMAKE_FILE "${MEDNAFEN_SOURCE_DIR}/Makefile.in")

if(NOT EXISTS "${MEDNAFEN_AUTOMAKE_FILE}")
    message(FATAL_ERROR "Mednafen source tree not found at ${MEDNAFEN_ROOT}")
endif()

file(READ "${MEDNAFEN_AUTOMAKE_FILE}" _mednafen_makefile)
string(FIND "${_mednafen_makefile}" "am__mednafen_SOURCES_DIST = " _sources_start)
if(_sources_start EQUAL -1)
    message(FATAL_ERROR "Could not read the Mednafen source list from Makefile.in")
endif()

string(SUBSTRING "${_mednafen_makefile}" ${_sources_start} -1 _sources_text)
string(FIND "${_sources_text}" "\n@HAVE_SDL" _sources_end)
if(_sources_end EQUAL -1)
    message(FATAL_ERROR "Could not find the end of the Mednafen source list")
endif()
string(SUBSTRING "${_sources_text}" 0 ${_sources_end} _sources_text)
string(REGEX REPLACE "\\\\\r?\n[ \t]*" " " _sources_text "${_sources_text}")
string(REGEX MATCHALL "[A-Za-z0-9_./-]+\\.(cpp|c)" _mednafen_sources "${_sources_text}")

set(_common_source_directories
        cdplay
        cdrom
        cheat_formats
        compress
        demo
        hash
        minilzo
        mthreading
        net
        resampler
        sound
        string
        time
        video)
set(_mednafen_core_sources)
set(_generated_include_dir "${CMAKE_CURRENT_BINARY_DIR}/generated/include")

file(MAKE_DIRECTORY
        "${_generated_include_dir}/minilzo"
        "${_generated_include_dir}/trio"
        "${_generated_include_dir}/zstd")
configure_file(
        "${MEDNAFEN_ROOT}/include/minilzo_internal/minilzo.h"
        "${_generated_include_dir}/minilzo/minilzo.h"
        COPYONLY)
foreach(_header trio.h triodef.h trionan.h triop.h triostr.h)
    configure_file(
            "${MEDNAFEN_SOURCE_DIR}/trio/${_header}"
            "${_generated_include_dir}/trio/${_header}"
            COPYONLY)
endforeach()
configure_file(
        "${MEDNAFEN_SOURCE_DIR}/zstd/zstd.h"
        "${_generated_include_dir}/zstd/zstd.h"
        COPYONLY)

foreach(_source IN LISTS _mednafen_sources)
    get_filename_component(_directory "${_source}" DIRECTORY)
    get_filename_component(_filename "${_source}" NAME)

    if(_directory STREQUAL "")
        if(NOT _filename MATCHES "^(testsexp|win32-common)\\.")
            list(APPEND _mednafen_core_sources "${MEDNAFEN_SOURCE_DIR}/${_source}")
        endif()
    elseif(_directory MATCHES "^psx(/|$)")
        if(NOT _filename MATCHES "^(debug|dis)\\.")
            list(APPEND _mednafen_core_sources "${MEDNAFEN_SOURCE_DIR}/${_source}")
        endif()
    elseif(_directory IN_LIST _common_source_directories)
        if(_filename MATCHES "^CDAFReader_(Vorbis|MPC|FLAC)\\.")
            continue()
        endif()
        if(_directory STREQUAL "time" AND NOT _filename STREQUAL "Time_POSIX.cpp")
            continue()
        endif()
        if(_directory STREQUAL "mthreading" AND NOT _filename STREQUAL "MThreading_POSIX.cpp")
            continue()
        endif()
        if(_directory STREQUAL "net" AND NOT _filename MATCHES "^(Net|Net_POSIX)\\.cpp$")
            continue()
        endif()
        list(APPEND _mednafen_core_sources "${MEDNAFEN_SOURCE_DIR}/${_source}")
    elseif(_directory STREQUAL "cputest" AND _filename STREQUAL "cputest.c")
        list(APPEND _mednafen_core_sources "${MEDNAFEN_SOURCE_DIR}/${_source}")
    endif()
endforeach()

list(APPEND _mednafen_core_sources
        "${MEDNAFEN_SOURCE_DIR}/testsexp.cpp"
        "${MEDNAFEN_SOURCE_DIR}/quicklz/quicklz.c"
        "${MEDNAFEN_SOURCE_DIR}/trio/trio.c"
        "${MEDNAFEN_SOURCE_DIR}/trio/trionan.c"
        "${MEDNAFEN_SOURCE_DIR}/trio/triostr.c"
        "${MEDNAFEN_SOURCE_DIR}/zstd/common/entropy_common.c"
        "${MEDNAFEN_SOURCE_DIR}/zstd/common/error_private.c"
        "${MEDNAFEN_SOURCE_DIR}/zstd/common/fse_decompress.c"
        "${MEDNAFEN_SOURCE_DIR}/zstd/common/xxhash.c"
        "${MEDNAFEN_SOURCE_DIR}/zstd/common/zstd_common.c"
        "${MEDNAFEN_SOURCE_DIR}/zstd/decompress/huf_decompress.c"
        "${MEDNAFEN_SOURCE_DIR}/zstd/decompress/zstd_ddict.c"
        "${MEDNAFEN_SOURCE_DIR}/zstd/decompress/zstd_decompress_block.c"
        "${MEDNAFEN_SOURCE_DIR}/zstd/decompress/zstd_decompress.c")
list(REMOVE_DUPLICATES _mednafen_core_sources)

add_library(mednafen_core STATIC ${_mednafen_core_sources})
set_target_properties(mednafen_core PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        CXX_STANDARD 14
        CXX_STANDARD_REQUIRED ON)
target_compile_features(mednafen_core PUBLIC cxx_std_14)
target_compile_definitions(mednafen_core
        PUBLIC WANT_PSX_EMU=1 HAVE_POSIX_SOCKETS=1 MDFN_PSS_STYLE=1 SIZEOF_VOID_P=8 LSB_FIRST=1
        SIZEOF_CHAR=1 SIZEOF_SHORT=2 SIZEOF_INT=4 SIZEOF_LONG=8
        SIZEOF_LONG_LONG=8 SIZEOF_OFF_T=8 SIZEOF_PTRDIFF_T=8 SIZEOF_SIZE_T=8
        MEDNAFEN_VERSION=\"1.32.1\" MEDNAFEN_VERSION_NUMERIC=0x00103201
        PACKAGE=\"mednafen\" HAVE_MKDIR=1 MKDIR_TAKES_ONE_ARG=0
        MEDNAFEN_ANDROID_MINIMAL_CDDA=1
        PRIVATE ZSTD_NO_TRACE=1 ZSTD_HAVE_WEAK_SYMBOLS=0)
target_include_directories(mednafen_core
        BEFORE PUBLIC "${_generated_include_dir}"
        PUBLIC "${MEDNAFEN_ROOT}/include"
        PRIVATE "${MEDNAFEN_SOURCE_DIR}/zstd")
target_compile_options(mednafen_core PRIVATE -fsigned-char -fwrapv -idirafter "${MEDNAFEN_SOURCE_DIR}")

find_library(ANDROID_Z_LIBRARY z REQUIRED)
target_link_libraries(mednafen_core PUBLIC "${ANDROID_Z_LIBRARY}")

add_library(main SHARED main.cpp)
target_compile_features(main PRIVATE cxx_std_14)
target_include_directories(main PRIVATE "${MEDNAFEN_SOURCE_DIR}/video")
target_link_libraries(main PRIVATE mednafen_core SDL2)

if(TARGET SDL2main)
    target_link_libraries(main PRIVATE SDL2main)
endif()
