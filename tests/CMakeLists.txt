# Unit tests for engine and game code. They need no game data and no display.
#
#   cmake -S tests -B build-tests
#   cmake --build build-tests --config Release
#   ctest --test-dir build-tests -C Release --output-on-failure
cmake_minimum_required(VERSION 3.25)
project(iocod-tests LANGUAGES C)

# The MP3 codec needs libmpg123, found or built the same way as for the client.
# Included before enable_testing() so that mpg123's own tests are not added.
set(USE_CODEC_MP3 ON)
set(BUILD_CLIENT ON)
option(USE_INTERNAL_MPG123 "Build libmpg123 from source" ON)
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/libraries/mpg123.cmake)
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

# New tests register themselves in cases/<name>.cmake, so that branches do not
# all append to this file. The files are read after it, so they see what it sets.
file(GLOB TEST_CASES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/cases/*.cmake)
foreach(case IN LISTS TEST_CASES)
    cmake_language(EVAL CODE "cmake_language(DEFER CALL include [[${case}]])")
endforeach()

iocod_test(hitloc ${SOURCE_DIR}/game/g_hitloc.c)
target_compile_definitions(test_hitloc PRIVATE QAGAME)

iocod_test(weapon_file ${SOURCE_DIR}/qcommon/bg_weapon_cod1.c
	${SOURCE_DIR}/qcommon/bg_reload_cod1.c)
target_compile_definitions(test_weapon_file PRIVATE QAGAME)

iocod_test(hud_handle)
iocod_test(hud_scale)
iocod_test(vehicle_def ${SOURCE_DIR}/game/g_vehicle_def.c)
iocod_test(vehicle_eye ${SOURCE_DIR}/qcommon/bg_vehicle_gun.c)
iocod_test(scrmsg ${SOURCE_DIR}/cgame/cg_scrmsg.c)
target_include_directories(test_scrmsg PRIVATE ${SOURCE_DIR}/cgame)
iocod_test(vehicle_gun ${SOURCE_DIR}/game/g_vehicle_gun.c ${SOURCE_DIR}/game/g_vehicle_def.c
    ${SOURCE_DIR}/qcommon/bg_vehicle_gun.c
    ${SOURCE_DIR}/qcommon/bg_turret.c ${SOURCE_DIR}/qcommon/xmodel_file.c ${SOURCE_DIR}/qcommon/xpose.c)
target_compile_definitions(test_vehicle_gun PRIVATE QAGAME)
iocod_test(vehicle_seat ${SOURCE_DIR}/game/g_vehicle_seat.c ${SOURCE_DIR}/game/g_vehicle_def.c
    ${SOURCE_DIR}/qcommon/bg_vehicle_seat.c
    ${SOURCE_DIR}/qcommon/bg_turret.c ${SOURCE_DIR}/qcommon/xmodel_file.c ${SOURCE_DIR}/qcommon/xpose.c)
target_compile_definitions(test_vehicle_seat PRIVATE QAGAME)
iocod_test(place ${SOURCE_DIR}/game/g_place.c)
target_compile_definitions(test_place PRIVATE QAGAME)
iocod_test(vehicle_ground ${SOURCE_DIR}/game/g_vehicle_ground.c ${SOURCE_DIR}/qcommon/xmodel_file.c
    ${SOURCE_DIR}/qcommon/xpose.c)
target_compile_definitions(test_vehicle_ground PRIVATE QAGAME)

iocod_test(vehicle_hull ${SOURCE_DIR}/game/g_vehicle_hull.c)
target_compile_definitions(test_vehicle_hull PRIVATE QAGAME)
iocod_test(patch_surface)
iocod_test(weapon_kick ${SOURCE_DIR}/qcommon/bg_kick_cod1.c ${SOURCE_DIR}/qcommon/bg_weapon_cod1.c)
target_compile_definitions(test_weapon_kick PRIVATE QAGAME)

iocod_test(reload ${SOURCE_DIR}/qcommon/bg_reload_cod1.c ${SOURCE_DIR}/qcommon/bg_weapon_cod1.c)
target_compile_definitions(test_reload PRIVATE QAGAME)

iocod_test(respawn ${SOURCE_DIR}/game/g_respawn.c)

iocod_test(damage_trigger ${SOURCE_DIR}/game/g_damage_trigger.c)

iocod_test(weapon_slot ${SOURCE_DIR}/game/g_weaponslot.c)

iocod_test(scr_startup ${SOURCE_DIR}/game/g_scr_startup.c)
iocod_test(ai ${SOURCE_DIR}/game/g_ai.c)

iocod_test(soundalias ${SOURCE_DIR}/qcommon/bg_soundalias.c)

iocod_test(sound_command ${SOURCE_DIR}/game/g_sound.c)

iocod_test(spawnpoint ${SOURCE_DIR}/game/g_spawnpoint.c)
target_compile_definitions(test_spawnpoint PRIVATE QAGAME)

iocod_test(vehicle_drop ${SOURCE_DIR}/game/g_spawnpoint.c)
target_compile_definitions(test_vehicle_drop PRIVATE QAGAME)
iocod_test(corpse ${SOURCE_DIR}/game/g_corpse.c)

iocod_test(default_cfg ${SOURCE_DIR}/qcommon/default_cfg.c)

iocod_test(fog ${SOURCE_DIR}/game/g_fog.c)
iocod_test(scr_level ${SOURCE_DIR}/game/g_scr_level.c)
target_include_directories(test_scr_level PRIVATE ${SOURCE_DIR}/thirdparty/libgsc/include)
iocod_test(impacts ${SOURCE_DIR}/qcommon/bg_impacts.c)
iocod_test(script_fx ${SOURCE_DIR}/game/g_fx.c ${SOURCE_DIR}/qcommon/bg_impacts.c
	${SOURCE_DIR}/game/g_sound.c)
target_compile_definitions(test_script_fx PRIVATE QAGAME)
iocod_test(scr_cvar ${SOURCE_DIR}/cgame/cg_scrcvar.c)

iocod_test(score_deaths ${SOURCE_DIR}/cgame/cg_scoredeaths.c)

iocod_test(scr_message ${SOURCE_DIR}/cgame/cg_scrmsg.c)

iocod_test(cg_hint ${SOURCE_DIR}/cgame/cg_hint.c)

iocod_test(compass ${SOURCE_DIR}/cgame/cg_compass.c)

iocod_test(nextbundle ${SOURCE_DIR}/renderercommon/tr_nextbundle.c)
iocod_test(sunfile ${SOURCE_DIR}/renderercommon/tr_sunfile.c)
iocod_test(xmodelcoll ${SOURCE_DIR}/qcommon/cm_xmodelcoll.c)
iocod_test(step_sound ${SOURCE_DIR}/cgame/cg_stepsound.c)
iocod_test(spread ${SOURCE_DIR}/qcommon/bg_spread_cod1.c)

iocod_test(systeminfo ${SOURCE_DIR}/client/cl_systeminfo.c)

iocod_test(efx ${SOURCE_DIR}/qcommon/bg_efx.c)
iocod_test(fxsim ${SOURCE_DIR}/cgame/cg_fxsim.c ${SOURCE_DIR}/qcommon/bg_efx.c)
target_include_directories(test_fxsim PRIVATE ${SOURCE_DIR}/cgame)

iocod_test(net_delta ${SOURCE_DIR}/qcommon/msg.c ${SOURCE_DIR}/qcommon/huffman.c)

set(PMOVE_SOURCES ${SOURCE_DIR}/game/bg_pmove.c ${SOURCE_DIR}/game/bg_slidemove.c ${SOURCE_DIR}/game/bg_misc.c
    ${SOURCE_DIR}/qcommon/bg_turret.c)
iocod_test(stairs ${PMOVE_SOURCES})
target_compile_definitions(test_stairs PRIVATE QAGAME)

iocod_test(view_bob ${PMOVE_SOURCES})
target_compile_definitions(test_view_bob PRIVATE QAGAME)

iocod_test(sprint ${PMOVE_SOURCES})
target_compile_definitions(test_sprint PRIVATE QAGAME)

# The script VM builds on its own, without the engine sources the others need
set(GSC_DIR ${SOURCE_DIR}/thirdparty/libgsc)
iocod_test(script_number ${GSC_DIR}/visitor.c ${GSC_DIR}/compiler.c ${GSC_DIR}/traverse.c
    ${GSC_DIR}/parse.c ${GSC_DIR}/vm.c ${GSC_DIR}/precedence.c ${GSC_DIR}/library.c ${GSC_DIR}/main.c)
target_include_directories(test_script_number PRIVATE ${GSC_DIR}/include)

# The script VM builds on its own, without the engine sources the others need
add_executable(test_gsc_notify test_gsc_notify.c
    ${GSC_DIR}/compiler.c
    ${GSC_DIR}/library.c
    ${GSC_DIR}/main.c
    ${GSC_DIR}/parse.c
    ${GSC_DIR}/precedence.c
    ${GSC_DIR}/traverse.c
    ${GSC_DIR}/visitor.c
    ${GSC_DIR}/vm.c)
target_include_directories(test_gsc_notify PRIVATE ${GSC_DIR}/include)
if(UNIX)
    target_link_libraries(test_gsc_notify PRIVATE m)
endif()
add_test(NAME gsc_notify COMMAND test_gsc_notify)

set(RTWORLD_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../code/rtworld)
iocod_test(rt_sun ${RTWORLD_DIR}/rt_sun.c)
target_include_directories(test_rt_sun PRIVATE ${RTWORLD_DIR})
iocod_test(rt_moving ${RTWORLD_DIR}/rt_moving.c)
target_include_directories(test_rt_moving PRIVATE ${RTWORLD_DIR})

find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME testmap COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_testmap.py)
    add_test(NAME give_command COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_give_command.py)
    add_test(NAME slot_keys COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_slot_keys.py)
    add_test(NAME scoreboard COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_scoreboard.py)
    add_test(NAME renderer_sources COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_renderer_sources.py)
    add_test(NAME view_interpolation COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_view_interpolation.py)
    add_test(NAME gettime COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_gettime.py)
endif()

iocod_test(character ${SOURCE_DIR}/game/bg_character.c)

iocod_test(playeranim ${SOURCE_DIR}/game/bg_playeranim.c)

iocod_test(xmodel_attach ${SOURCE_DIR}/qcommon/xpose.c)
iocod_test(xmodel_file ${SOURCE_DIR}/qcommon/xmodel_file.c ${SOURCE_DIR}/qcommon/xanim_file.c
    ${SOURCE_DIR}/qcommon/xpose.c)
iocod_test(hitbox ${SOURCE_DIR}/qcommon/xpose.c)

iocod_test(mp3 ${CMAKE_CURRENT_SOURCE_DIR}/../code/client/snd_codec_mp3.c)
target_compile_definitions(test_mp3 PRIVATE USE_CODEC_MP3)
target_include_directories(test_mp3 PRIVATE ${MPG123_INCLUDE_DIRS})
target_link_libraries(test_mp3 PRIVATE ${MPG123_LIBRARIES})

iocod_test(tracer ${SOURCE_DIR}/cgame/cg_tracer.c ${SOURCE_DIR}/qcommon/q_math.c)
