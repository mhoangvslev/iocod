iocod_test(flash_light ${SOURCE_DIR}/client/cl_flash.c ${SOURCE_DIR}/cgame/cg_fxsim.c
	${SOURCE_DIR}/qcommon/bg_efx.c)
target_include_directories(test_flash_light PRIVATE ${SOURCE_DIR}/client ${SOURCE_DIR}/cgame)
