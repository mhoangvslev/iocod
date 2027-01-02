if(NOT USE_CODEC_VORBIS)
    return()
endif()

if(NOT BUILD_CLIENT)
    return()
endif()

include(utils/disable_warnings)
include(utils/submodule)

set(INTERNAL_OGG_DIR ${SOURCE_DIR}/thirdparty/ogg)

if(USE_INTERNAL_OGG)
    require_submodule(${INTERNAL_OGG_DIR})
    submodule_sources(OGG_SOURCES ${INTERNAL_OGG_DIR} "" src/*.c)
    disable_warnings(${OGG_SOURCES})
    # libogg's own build writes this header
    set(INCLUDE_INTTYPES_H 1)
    set(INCLUDE_STDINT_H 1)
    set(INCLUDE_SYS_TYPES_H 1)
    foreach(BITS 16 32 64)
        set(SIZE${BITS} int${BITS}_t)
        set(USIZE${BITS} uint${BITS}_t)
    endforeach()
    configure_file(${INTERNAL_OGG_DIR}/include/ogg/config_types.h.in
        ${CMAKE_BINARY_DIR}/ogg/include/ogg/config_types.h @ONLY)

    set(OGG_INCLUDE_DIRS ${INTERNAL_OGG_DIR}/include ${CMAKE_BINARY_DIR}/ogg/include)
    list(APPEND CLIENT_LIBRARY_SOURCES ${OGG_SOURCES})
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(OGG REQUIRED ogg)
endif()

list(APPEND CLIENT_LIBRARIES ${OGG_LIBRARIES})
list(APPEND CLIENT_INCLUDE_DIRS ${OGG_INCLUDE_DIRS})
list(APPEND CLIENT_DEFINITIONS ${OGG_DEFINITIONS})
