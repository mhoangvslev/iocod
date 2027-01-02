if(NOT BUILD_GAME_LIBRARIES AND NOT BUILD_GAME_QVMS)
    return()
endif()

include(utils/qvm_tools)
include(utils/set_output_dirs)

set(CGAME_SOURCES
    ${SOURCE_DIR}/cgame/cg_main.c
    ${SOURCE_DIR}/cgame/cg_newdraw.c
    ${SOURCE_DIR}/cgame/cg_blob.c
    ${SOURCE_DIR}/cgame/cg_compass.c
    ${SOURCE_DIR}/cgame/cg_gametype.c
    ${SOURCE_DIR}/cgame/cg_sprint.c
    ${SOURCE_DIR}/cgame/cg_stepsound.c
    ${SOURCE_DIR}/cgame/cg_thirdperson.c
    ${SOURCE_DIR}/cgame/cg_tracer.c
    ${SOURCE_DIR}/ui/ui_shared.c
    ${SOURCE_DIR}/game/bg_misc.c
    ${SOURCE_DIR}/game/bg_pmove.c
    ${SOURCE_DIR}/qcommon/bg_turret.c
    ${SOURCE_DIR}/qcommon/bg_vehicle_gun.c
    ${SOURCE_DIR}/qcommon/bg_vehicle_seat.c
    ${SOURCE_DIR}/qcommon/bg_gunner.c
    ${SOURCE_DIR}/game/bg_slidemove.c
    ${SOURCE_DIR}/game/bg_lib.c
    ${SOURCE_DIR}/cgame/cg_consolecmds.c
    ${SOURCE_DIR}/cgame/cg_draw.c
    ${SOURCE_DIR}/cgame/cg_drawtools.c
    ${SOURCE_DIR}/cgame/cg_effects.c
    ${SOURCE_DIR}/cgame/cg_ents.c
    ${SOURCE_DIR}/cgame/cg_event.c
    ${SOURCE_DIR}/cgame/cg_info.c
    ${SOURCE_DIR}/cgame/cg_localents.c
    ${SOURCE_DIR}/cgame/cg_marks.c
    ${SOURCE_DIR}/cgame/cg_particles.c
    ${SOURCE_DIR}/cgame/cg_players.c
    ${SOURCE_DIR}/cgame/cg_playerstate.c
    ${SOURCE_DIR}/cgame/cg_predict.c
    ${SOURCE_DIR}/cgame/cg_scoreboard.c
    ${SOURCE_DIR}/cgame/cg_servercmds.c
    ${SOURCE_DIR}/cgame/cg_scrcvar.c
    ${SOURCE_DIR}/cgame/cg_scoredeaths.c
    ${SOURCE_DIR}/cgame/cg_snapshot.c
    ${SOURCE_DIR}/cgame/cg_view.c
    ${SOURCE_DIR}/cgame/cg_weapons.c
)

if(BUILD_STANDALONE)
    list(APPEND CGAME_SOURCES
        ${SOURCE_DIR}/cgame/cg_codscoreboard.c
        ${SOURCE_DIR}/cgame/cg_character.c
        ${SOURCE_DIR}/game/bg_playeranim.c
        ${SOURCE_DIR}/cgame/cg_fx.c
        ${SOURCE_DIR}/cgame/cg_shake.c
    ${SOURCE_DIR}/cgame/cg_turret.c
    ${SOURCE_DIR}/cgame/cg_vehicle_gun.c
        ${SOURCE_DIR}/cgame/cg_fxsim.c
        ${SOURCE_DIR}/cgame/cg_fxsound.c
        ${SOURCE_DIR}/cgame/cg_weather.c
        ${SOURCE_DIR}/qcommon/bg_weather.c
        ${SOURCE_DIR}/qcommon/bg_efx.c
        ${SOURCE_DIR}/qcommon/bg_weapon_cod1.c
        ${SOURCE_DIR}/cgame/cg_scrmsg.c
        ${SOURCE_DIR}/cgame/cg_shock.c
        ${SOURCE_DIR}/ui/ui_localize.c)
endif()

set(CGAME_BINARY_SOURCES ${SOURCE_DIR}/cgame/cg_syscalls.c)
set(CGAME_QVM_SOURCES ${SOURCE_DIR}/cgame/cg_syscalls.asm)

set(GAME_SOURCES
    ${SOURCE_DIR}/game/g_main.c
    ${SOURCE_DIR}/game/ai_chat.c
    ${SOURCE_DIR}/game/ai_cmd.c
    ${SOURCE_DIR}/game/ai_dmnet.c
    ${SOURCE_DIR}/game/ai_dmq3.c
    ${SOURCE_DIR}/game/ai_main.c
    ${SOURCE_DIR}/game/ai_team.c
    ${SOURCE_DIR}/game/ai_vcmd.c
    ${SOURCE_DIR}/game/bg_misc.c
    ${SOURCE_DIR}/game/bg_pmove.c
    ${SOURCE_DIR}/qcommon/bg_turret.c
    ${SOURCE_DIR}/qcommon/bg_vehicle_gun.c
    ${SOURCE_DIR}/qcommon/bg_vehicle_seat.c
    ${SOURCE_DIR}/qcommon/bg_gunner.c
    ${SOURCE_DIR}/game/bg_slidemove.c
    ${SOURCE_DIR}/game/bg_lib.c
    ${SOURCE_DIR}/game/g_active.c
    ${SOURCE_DIR}/game/g_respawn.c
    ${SOURCE_DIR}/game/g_damage_trigger.c
    ${SOURCE_DIR}/game/g_scr_startup.c
    ${SOURCE_DIR}/game/g_scr_math.c
    ${SOURCE_DIR}/game/g_ai.c
    ${SOURCE_DIR}/game/g_vehicle_def.c
    ${SOURCE_DIR}/game/g_vehicle_hull.c
    ${SOURCE_DIR}/game/g_place.c
    ${SOURCE_DIR}/game/g_vehicle_ground.c
    ${SOURCE_DIR}/game/g_spawnpoint.c
    ${SOURCE_DIR}/game/g_weaponslot.c
    ${SOURCE_DIR}/game/g_arenas.c
    ${SOURCE_DIR}/game/g_bot.c
    ${SOURCE_DIR}/game/g_client.c
    ${SOURCE_DIR}/game/g_corpse.c
    ${SOURCE_DIR}/game/g_cmds.c
    ${SOURCE_DIR}/game/g_combat.c
    ${SOURCE_DIR}/game/g_items.c
    ${SOURCE_DIR}/game/g_mem.c
    ${SOURCE_DIR}/game/g_misc.c
    ${SOURCE_DIR}/game/g_missile.c
    ${SOURCE_DIR}/game/g_mover.c
    ${SOURCE_DIR}/game/g_session.c
    ${SOURCE_DIR}/game/g_spawn.c
    ${SOURCE_DIR}/game/g_svcmds.c
    ${SOURCE_DIR}/game/g_target.c
    ${SOURCE_DIR}/game/g_testclient.c
    ${SOURCE_DIR}/game/g_team.c
    ${SOURCE_DIR}/game/g_trigger.c
    ${SOURCE_DIR}/game/g_utils.c
    ${SOURCE_DIR}/game/g_weapon.c
)

set(GAME_BINARY_SOURCES ${SOURCE_DIR}/game/g_syscalls.c)
set(GAME_QVM_SOURCES ${SOURCE_DIR}/game/g_syscalls.asm)

if(BUILD_STANDALONE)
    # GSC scripting sources — same set used by client.cmake for the client binary
    set(GAME_GSC_SOURCES
        ${SOURCE_DIR}/thirdparty/libgsc/visitor.c
        ${SOURCE_DIR}/thirdparty/libgsc/compiler.c
        ${SOURCE_DIR}/thirdparty/libgsc/traverse.c
        ${SOURCE_DIR}/thirdparty/libgsc/parse.c
        ${SOURCE_DIR}/thirdparty/libgsc/vm.c
        ${SOURCE_DIR}/thirdparty/libgsc/precedence.c
        ${SOURCE_DIR}/thirdparty/libgsc/library.c
        ${SOURCE_DIR}/thirdparty/libgsc/main.c
    )

    list(APPEND GAME_SOURCES
        ${SOURCE_DIR}/game/g_scr.c
        ${SOURCE_DIR}/game/g_scr_persist.c
    ${SOURCE_DIR}/game/g_scr_level.c
        ${SOURCE_DIR}/game/g_weapon_cod1.c
        ${SOURCE_DIR}/game/g_fog.c
        ${SOURCE_DIR}/game/g_weather.c
        ${SOURCE_DIR}/qcommon/bg_weather.c
        ${SOURCE_DIR}/game/g_sound.c
        ${SOURCE_DIR}/game/g_fx.c
        ${SOURCE_DIR}/game/g_scr_say.c
        ${SOURCE_DIR}/game/g_scr_shock.c
        ${SOURCE_DIR}/game/g_scr_mover.c
        ${SOURCE_DIR}/qcommon/bg_impacts.c
        ${SOURCE_DIR}/game/g_hitloc.c
        ${SOURCE_DIR}/game/g_hitbox.c
        ${SOURCE_DIR}/game/g_penetrate.c
        ${SOURCE_DIR}/game/g_turret.c
        ${SOURCE_DIR}/game/g_vehicle_gun.c
        ${SOURCE_DIR}/game/g_vehicle_seat.c
        ${SOURCE_DIR}/qcommon/bg_weapon_cod1.c
        ${SOURCE_DIR}/qcommon/bg_gunsway_cod1.c
        ${SOURCE_DIR}/qcommon/bg_kick_cod1.c
        ${SOURCE_DIR}/game/bg_playeranim.c
        ${SOURCE_DIR}/qcommon/xpose.c
        ${SOURCE_DIR}/qcommon/xmodel_file.c
        ${SOURCE_DIR}/qcommon/xanim_file.c
        ${SOURCE_DIR}/qcommon/bg_reload_cod1.c
        ${SOURCE_DIR}/qcommon/bg_spread_cod1.c
        ${GAME_GSC_SOURCES}
    )

    # Vendored GSC emits many warnings under ioq3 flags — suppress them
    set_source_files_properties(${GAME_GSC_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")
endif()

if(BUILD_STANDALONE)
    # Standalone (CoD1) mode: use the missionpack UI which reads menus.txt
    # and supports assetGlobalDef, CoD1 menu commands, etc.
    set(UI_SOURCES
        ${SOURCE_DIR}/ui/ui_main.c
        ${SOURCE_DIR}/ui/ui_atoms.c
        ${SOURCE_DIR}/ui/ui_gameinfo.c
        ${SOURCE_DIR}/ui/ui_players.c
        ${SOURCE_DIR}/ui/ui_shared.c
        ${SOURCE_DIR}/ui/ui_localize.c
        ${SOURCE_DIR}/game/bg_misc.c
        ${SOURCE_DIR}/game/bg_lib.c
    )
else()
    set(UI_SOURCES
        ${SOURCE_DIR}/q3_ui/ui_main.c
        ${SOURCE_DIR}/game/bg_misc.c
        ${SOURCE_DIR}/game/bg_lib.c
        ${SOURCE_DIR}/q3_ui/ui_addbots.c
        ${SOURCE_DIR}/q3_ui/ui_atoms.c
        ${SOURCE_DIR}/q3_ui/ui_cdkey.c
        ${SOURCE_DIR}/q3_ui/ui_cinematics.c
        ${SOURCE_DIR}/q3_ui/ui_confirm.c
        ${SOURCE_DIR}/q3_ui/ui_connect.c
        ${SOURCE_DIR}/q3_ui/ui_controls2.c
        ${SOURCE_DIR}/q3_ui/ui_credits.c
        ${SOURCE_DIR}/q3_ui/ui_demo2.c
        ${SOURCE_DIR}/q3_ui/ui_display.c
        ${SOURCE_DIR}/q3_ui/ui_gameinfo.c
        ${SOURCE_DIR}/q3_ui/ui_ingame.c
        ${SOURCE_DIR}/q3_ui/ui_loadconfig.c
        ${SOURCE_DIR}/q3_ui/ui_menu.c
        ${SOURCE_DIR}/q3_ui/ui_mfield.c
        ${SOURCE_DIR}/q3_ui/ui_mods.c
        ${SOURCE_DIR}/q3_ui/ui_network.c
        ${SOURCE_DIR}/q3_ui/ui_options.c
        ${SOURCE_DIR}/q3_ui/ui_playermodel.c
        ${SOURCE_DIR}/q3_ui/ui_players.c
        ${SOURCE_DIR}/q3_ui/ui_playersettings.c
        ${SOURCE_DIR}/q3_ui/ui_preferences.c
        ${SOURCE_DIR}/q3_ui/ui_qmenu.c
        ${SOURCE_DIR}/q3_ui/ui_removebots.c
        ${SOURCE_DIR}/q3_ui/ui_saveconfig.c
        ${SOURCE_DIR}/q3_ui/ui_serverinfo.c
        ${SOURCE_DIR}/q3_ui/ui_servers2.c
        ${SOURCE_DIR}/q3_ui/ui_setup.c
        ${SOURCE_DIR}/q3_ui/ui_sound.c
        ${SOURCE_DIR}/q3_ui/ui_sparena.c
        ${SOURCE_DIR}/q3_ui/ui_specifyserver.c
        ${SOURCE_DIR}/q3_ui/ui_splevel.c
        ${SOURCE_DIR}/q3_ui/ui_sppostgame.c
        ${SOURCE_DIR}/q3_ui/ui_spskill.c
        ${SOURCE_DIR}/q3_ui/ui_startserver.c
        ${SOURCE_DIR}/q3_ui/ui_team.c
        ${SOURCE_DIR}/q3_ui/ui_teamorders.c
        ${SOURCE_DIR}/q3_ui/ui_video.c
    )
endif()

set(UI_BINARY_SOURCES ${SOURCE_DIR}/ui/ui_syscalls.c)
set(UI_QVM_SOURCES ${SOURCE_DIR}/ui/ui_syscalls.asm)

set(GAME_MODULE_SHARED_SOURCES
    ${SOURCE_DIR}/qcommon/q_math.c
    ${SOURCE_DIR}/qcommon/q_shared.c
    ${SOURCE_DIR}/game/bg_character.c
)

set(CGAME_SOURCES_BASEGAME ${CGAME_SOURCES} ${GAME_MODULE_SHARED_SOURCES})
set(GAME_SOURCES_BASEGAME ${GAME_SOURCES} ${GAME_MODULE_SHARED_SOURCES})
set(UI_SOURCES_BASEGAME ${UI_SOURCES} ${GAME_MODULE_SHARED_SOURCES})

if(BUILD_GAME_LIBRARIES)
    set(CGAME_MODULE_BINARY ${CGAME_MODULE})
    set(GAME_MODULE_BINARY ${GAME_MODULE})
    set(UI_MODULE_BINARY ${UI_MODULE})

    set(CGAME_MODULE_BINARY_BASEGAME ${CGAME_MODULE_BINARY}_${BASEGAME})
    set(GAME_MODULE_BINARY_BASEGAME ${GAME_MODULE_BINARY}_${BASEGAME})
    set(UI_MODULE_BINARY_BASEGAME ${UI_MODULE_BINARY}_${BASEGAME})

    add_library(                ${CGAME_MODULE_BINARY_BASEGAME} SHARED ${CGAME_SOURCES_BASEGAME} ${CGAME_BINARY_SOURCES})
    target_compile_definitions( ${CGAME_MODULE_BINARY_BASEGAME} PRIVATE CGAME $<$<BOOL:${BUILD_STANDALONE}>:STANDALONE>)
    target_link_libraries(      ${CGAME_MODULE_BINARY_BASEGAME} PRIVATE ${COMMON_LIBRARIES})
    set_target_properties(      ${CGAME_MODULE_BINARY_BASEGAME} PROPERTIES OUTPUT_NAME ${CGAME_MODULE_BINARY})
    set_output_dirs(            ${CGAME_MODULE_BINARY_BASEGAME} SUBDIRECTORY ${BASEGAME})

    add_library(                ${GAME_MODULE_BINARY_BASEGAME} SHARED ${GAME_SOURCES_BASEGAME} ${GAME_BINARY_SOURCES})
    target_compile_definitions( ${GAME_MODULE_BINARY_BASEGAME} PRIVATE QAGAME $<$<BOOL:${BUILD_STANDALONE}>:STANDALONE>)
    target_link_libraries(      ${GAME_MODULE_BINARY_BASEGAME} PRIVATE ${COMMON_LIBRARIES})
    set_target_properties(      ${GAME_MODULE_BINARY_BASEGAME} PROPERTIES OUTPUT_NAME ${GAME_MODULE_BINARY})
    set_output_dirs(            ${GAME_MODULE_BINARY_BASEGAME} SUBDIRECTORY ${BASEGAME})

    add_library(                ${UI_MODULE_BINARY_BASEGAME} SHARED ${UI_SOURCES_BASEGAME} ${UI_BINARY_SOURCES})
    target_compile_definitions( ${UI_MODULE_BINARY_BASEGAME} PRIVATE UI $<$<BOOL:${BUILD_STANDALONE}>:STANDALONE>)
    target_link_libraries(      ${UI_MODULE_BINARY_BASEGAME} PRIVATE ${COMMON_LIBRARIES})
    set_target_properties(      ${UI_MODULE_BINARY_BASEGAME} PROPERTIES OUTPUT_NAME ${UI_MODULE_BINARY})
    set_output_dirs(            ${UI_MODULE_BINARY_BASEGAME} SUBDIRECTORY ${BASEGAME})
endif()

if(BUILD_GAME_QVMS)
    set(CGAME_MODULE_QVM_BASEGAME ${CGAME_MODULE}qvm_${BASEGAME})
    set(GAME_MODULE_QVM_BASEGAME ${GAME_MODULE}qvm_${BASEGAME})
    set(UI_MODULE_QVM_BASEGAME ${UI_MODULE}qvm_${BASEGAME})

    add_qvm(${CGAME_MODULE_QVM_BASEGAME}
        DEFINITIONS CGAME
        OUTPUT_NAME ${CGAME_MODULE}
        OUTPUT_DIRECTORY ${BASEGAME}/vm
        SOURCES ${CGAME_SOURCES_BASEGAME} ${CGAME_QVM_SOURCES})

    add_qvm(${GAME_MODULE_QVM_BASEGAME}
        DEFINITIONS QAGAME
        OUTPUT_NAME ${GAME_MODULE}
        OUTPUT_DIRECTORY ${BASEGAME}/vm
        SOURCES ${GAME_SOURCES_BASEGAME} ${GAME_QVM_SOURCES})

    add_qvm(${UI_MODULE_QVM_BASEGAME}
        DEFINITIONS UI
        OUTPUT_NAME ${UI_MODULE}
        OUTPUT_DIRECTORY ${BASEGAME}/vm
        SOURCES ${UI_SOURCES_BASEGAME} ${UI_QVM_SOURCES})
endif()
