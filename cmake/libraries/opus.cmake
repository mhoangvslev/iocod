if(NOT USE_CODEC_OPUS)
    return()
endif()

if(NOT BUILD_CLIENT)
    return()
endif()

include(utils/disable_warnings)
include(utils/submodule)

set(INTERNAL_OPUS_DIR ${SOURCE_DIR}/thirdparty/opus)
set(INTERNAL_OPUSFILE_DIR ${SOURCE_DIR}/thirdparty/opusfile)

if(USE_INTERNAL_OPUS)
    require_submodule(${INTERNAL_OPUS_DIR})
    require_submodule(${INTERNAL_OPUSFILE_DIR})
    # Float build in plain C: no fixed point, no processor-specific code
    submodule_sources(OPUS_SOURCES ${INTERNAL_OPUS_DIR}
        "arm|_compare|_demo|fixed|mapping_matrix|mips|opus_projection_|tests|x86"
        celt/*.c silk/*.c silk/float/*.c src/*.c)
    submodule_sources(OPUSFILE_SOURCES ${INTERNAL_OPUSFILE_DIR} "" src/*.c)
    disable_warnings(${OPUS_SOURCES} ${OPUSFILE_SOURCES})
    set(OPUS_INCLUDE_DIRS celt include silk silk/float src)
    list(TRANSFORM OPUS_INCLUDE_DIRS PREPEND ${INTERNAL_OPUS_DIR}/)
    set(OPUSFILE_INCLUDE_DIRS ${INTERNAL_OPUSFILE_DIR}/include ${INTERNAL_OPUSFILE_DIR}/src)
    set(OPUS_DEFINITIONS OPUS_BUILD HAVE_LRINTF FLOATING_POINT FLOAT_APPROX USE_ALLOCA)
    list(APPEND CLIENT_LIBRARY_SOURCES ${OPUS_SOURCES} ${OPUSFILE_SOURCES})
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(OPUS REQUIRED opus)
    pkg_check_modules(OPUSFILE REQUIRED opusfile)
endif()

list(APPEND CLIENT_LIBRARIES ${OPUS_LIBRARIES} ${OPUSFILE_LIBRARIES})
list(APPEND CLIENT_INCLUDE_DIRS ${OPUS_INCLUDE_DIRS} ${OPUSFILE_INCLUDE_DIRS})
list(APPEND CLIENT_DEFINITIONS USE_CODEC_OPUS ${OPUS_DEFINITIONS} ${OPUSFILE_DEFINITIONS})
