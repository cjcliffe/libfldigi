cmake_minimum_required(VERSION 3.14)
project(libfldigi VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(FLDIGI_BUILD_TESTS "Build libfldigi tests" ON)

if(MSVC)
    set(FLDIGI_STRICT_FLAGS /W4 /WX)
else()
    set(FLDIGI_STRICT_FLAGS -Wall -Wextra -Werror)
endif()

add_library(kissfft OBJECT
    external/kissfft/kiss_fft.c
    external/kissfft/kiss_fftr.c
)
target_include_directories(kissfft PUBLIC external/kissfft)
if(MSVC)
    # Vendored code builds at default warning level; silence its known warnings.
    target_compile_options(kissfft PRIVATE /wd4267)
endif()

add_library(fldigi
    src/version.c
    src/fft.c
    src/window.c
    src/resample.c
    src/fftfilt.c
    src/rtty.c
    src/cw.c
    src/dominoex.c
    src/mfsk.c
    src/pj_core.c
    src/olivia.c
    src/contestia.c
    src/thor.c
    src/psk.c
    src/throb.c
    src/ifkp.c
    src/fsq.c
    src/dtmf.c
    src/feld.c
    src/navtex.c
    src/mt63.c
)
target_include_directories(fldigi PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(fldigi PRIVATE kissfft)
if(UNIX)
    target_link_libraries(fldigi PUBLIC m)
endif()

target_compile_options(fldigi PRIVATE ${FLDIGI_STRICT_FLAGS})
if(BUILD_SHARED_LIBS)
    # The vendored objects join the shared link, so they need
    # position-independent code too.
    set_target_properties(kissfft PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()
if(BUILD_SHARED_LIBS AND MSVC)
    # No export annotations in the headers; export everything,
    # matching the Unix default visibility.
    set_target_properties(fldigi PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
endif()

if(FLDIGI_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
    add_subdirectory(tools)
endif()

include(GNUInstallDirs)
install(TARGETS fldigi
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY include/fldigi DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
