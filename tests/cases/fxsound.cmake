iocod_test(fxsound ${SOURCE_DIR}/cgame/cg_fxsound.c ${SOURCE_DIR}/qcommon/bg_efx.c)
target_include_directories(test_fxsound PRIVATE ${SOURCE_DIR}/cgame)
