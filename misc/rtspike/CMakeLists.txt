# The ray tracing spike builds on its own; the game does not use it.
#
#   cmake -S misc/rtspike -B build-rtspike
#   cmake --build build-rtspike --config Release
cmake_minimum_required(VERSION 3.25)
project(rtspike LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(THIRDPARTY ${CMAKE_CURRENT_SOURCE_DIR}/../../code/thirdparty)
set(RTWORLD ${CMAKE_CURRENT_SOURCE_DIR}/../../code/rtworld)

# Only the Vulkan headers are needed: the loader is opened at run time
find_path(VULKAN_HEADERS vulkan/vulkan.h HINTS $ENV{VULKAN_SDK}/Include $ENV{VULKAN_SDK}/include)
if(NOT VULKAN_HEADERS)
    include(FetchContent)
    FetchContent_Declare(vulkan_headers
        URL https://github.com/KhronosGroup/Vulkan-Headers/archive/refs/tags/v1.3.296.tar.gz)
    FetchContent_MakeAvailable(vulkan_headers)
    set(VULKAN_HEADERS ${vulkan_headers_SOURCE_DIR}/include)
endif()

file(GLOB JPEG_SOURCES ${THIRDPARTY}/jpeg-9f/j*.c)
add_executable(rtspike rtspike.c ${RTWORLD}/rt_core.c ${RTWORLD}/rt_sun.c ${RTWORLD}/rt_weather.c ${JPEG_SOURCES})
target_include_directories(rtspike PRIVATE ${VULKAN_HEADERS} ${RTWORLD} ${THIRDPARTY}/jpeg-9f)
if(MSVC)
    # MSVC doesn't understand __inline__, which libjpeg uses
    target_compile_definitions(rtspike PRIVATE __inline__=inline)
endif()

if(WIN32)
    set(SDL_DIR ${THIRDPARTY}/libs/win64)
    target_include_directories(rtspike PRIVATE ${THIRDPARTY}/SDL2/include)
    target_link_libraries(rtspike PRIVATE ${SDL_DIR}/SDL2.lib)
    add_custom_command(TARGET rtspike POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy ${SDL_DIR}/SDL2.dll $<TARGET_FILE_DIR:rtspike>)
else()
    find_package(SDL2 REQUIRED)
    target_include_directories(rtspike PRIVATE ${SDL2_INCLUDE_DIRS})
    target_link_libraries(rtspike PRIVATE ${SDL2_LIBRARIES} m)
endif()
