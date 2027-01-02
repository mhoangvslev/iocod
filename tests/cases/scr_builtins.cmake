set(scr_builtins_gsc ${SOURCE_DIR}/thirdparty/libgsc)
iocod_test(scr_builtins ${SOURCE_DIR}/game/g_scr_math.c
    ${scr_builtins_gsc}/compiler.c ${scr_builtins_gsc}/library.c ${scr_builtins_gsc}/main.c
    ${scr_builtins_gsc}/parse.c ${scr_builtins_gsc}/precedence.c ${scr_builtins_gsc}/traverse.c
    ${scr_builtins_gsc}/visitor.c ${scr_builtins_gsc}/vm.c)
target_include_directories(test_scr_builtins PRIVATE ${scr_builtins_gsc}/include)
