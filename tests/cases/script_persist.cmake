iocod_test(script_persist ${SOURCE_DIR}/game/g_scr_persist.c
    ${GSC_DIR}/compiler.c ${GSC_DIR}/library.c ${GSC_DIR}/main.c ${GSC_DIR}/parse.c
    ${GSC_DIR}/precedence.c ${GSC_DIR}/traverse.c ${GSC_DIR}/visitor.c ${GSC_DIR}/vm.c)
target_include_directories(test_script_persist PRIVATE ${GSC_DIR}/include)
