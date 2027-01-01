iocod_test(reload_sound ${SOURCE_DIR}/client/cl_reloadsound.c
    ${SOURCE_DIR}/qcommon/bg_weapon_cod1.c)
target_include_directories(test_reload_sound PRIVATE ${SOURCE_DIR}/client)
