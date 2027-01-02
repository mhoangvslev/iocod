iocod_test(script_endon
    ${GSC_DIR}/compiler.c ${GSC_DIR}/library.c ${GSC_DIR}/main.c ${GSC_DIR}/parse.c
    ${GSC_DIR}/precedence.c ${GSC_DIR}/traverse.c ${GSC_DIR}/visitor.c ${GSC_DIR}/vm.c)
target_include_directories(test_script_endon PRIVATE ${GSC_DIR}/include)
