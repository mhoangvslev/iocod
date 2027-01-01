# Unit tests for engine and game code. They need no game data and no display.
#
#   cmake -S tests -B build-tests
#   cmake --build build-tests --config Release
#   ctest --test-dir build-tests -C Release --output-on-failure
cmake_minimum_required(VERSION 3.25)
project(iocod-tests LANGUAGES C)

enable_testing()

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../code)

# Each test is its own program: the sources it covers plus stubs for what they call
function(iocod_test name)
    add_executable(test_${name} test_${name}.c stubs.c
        ${SOURCE_DIR}/qcommon/q_shared.c
        ${SOURCE_DIR}/qcommon/q_math.c
        ${ARGN})
    target_include_directories(test_${name} PRIVATE ${SOURCE_DIR}/qcommon ${SOURCE_DIR}/game)
    target_compile_definitions(test_${name} PRIVATE STANDALONE)
    if(UNIX)
        target_link_libraries(test_${name} PRIVATE m)
    endif()
    add_test(NAME ${name} COMMAND test_${name})
endfunction()

iocod_test(hitloc ${SOURCE_DIR}/game/g_hitloc.c)
target_compile_definitions(test_hitloc PRIVATE QAGAME)

iocod_test(weapon_file ${SOURCE_DIR}/qcommon/bg_weapon_cod1.c)
target_compile_definitions(test_weapon_file PRIVATE QAGAME)

iocod_test(net_delta ${SOURCE_DIR}/qcommon/msg.c ${SOURCE_DIR}/qcommon/huffman.c)

set(GSC_DIR ${SOURCE_DIR}/thirdparty/gsc)
iocod_test(script_number ${GSC_DIR}/visitor.c ${GSC_DIR}/compiler.c ${GSC_DIR}/traverse.c
    ${GSC_DIR}/parse.c ${GSC_DIR}/vm.c ${GSC_DIR}/precedence.c ${GSC_DIR}/library.c ${GSC_DIR}/main.c)
target_include_directories(test_script_number PRIVATE ${GSC_DIR}/include)
