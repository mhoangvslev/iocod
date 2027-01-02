# libmpg123 (LGPL 2.1), the MP3 decoder. Built from a pinned release unless
# USE_INTERNAL_MPG123 is off and the system has it. Also used by tests/.
if(NOT USE_CODEC_MP3 OR NOT BUILD_CLIENT OR TARGET libmpg123)
    return()
endif()

set(MPG123_FOUND FALSE)
if(NOT USE_INTERNAL_MPG123)
    find_package(PkgConfig)
    if(PkgConfig_FOUND)
        pkg_check_modules(MPG123 libmpg123)
    endif()
    if(NOT MPG123_FOUND)
        message(STATUS "No system libmpg123, building it from source")
    endif()
endif()

if(NOT MPG123_FOUND)
    include(FetchContent)
    set(MPG123_PATCH "")
    if(MSVC)
        set(MPG123_PATCH ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_LIST_DIR}/mpg123_msvc.cmake)
    endif()
    # SOURCE_SUBDIR names no CMake project, so this only downloads
    FetchContent_Declare(mpg123
        URL https://downloads.sourceforge.net/project/mpg123/mpg123/1.34.1/mpg123-1.34.1.tar.bz2
            https://www.mpg123.de/download/mpg123-1.34.1.tar.bz2
        URL_HASH SHA256=e96ff1978a60511fa2e23c06bcd056d81f57e2a11de7d3dcbbaca71975fcb0ad
        SOURCE_SUBDIR none
        PATCH_COMMAND "${MPG123_PATCH}")
    FetchContent_MakeAvailable(mpg123)

    function(add_mpg123)
        set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
        set(BUILD_LIBOUT123 OFF)
        set(BUILD_PROGRAMS OFF)
        set(BUILD_SHARED_LIBS OFF)
        # its assembly files need the C flags that pick the target, such as
        # -m32, or they are assembled for the build machine
        set(CMAKE_ASM_FLAGS "${CMAKE_C_FLAGS} ${CMAKE_ASM_FLAGS}")
        add_subdirectory(${mpg123_SOURCE_DIR}/ports/cmake ${mpg123_BINARY_DIR}/lib EXCLUDE_FROM_ALL)
    endfunction()
    add_mpg123()

    set(MPG123_LIBRARIES libmpg123)
    set(MPG123_INCLUDE_DIRS ${mpg123_SOURCE_DIR}/src/include)
endif()

list(APPEND CLIENT_LIBRARIES ${MPG123_LIBRARIES})
list(APPEND CLIENT_INCLUDE_DIRS ${MPG123_INCLUDE_DIRS})
list(APPEND CLIENT_DEFINITIONS USE_CODEC_MP3)
