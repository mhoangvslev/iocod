set(gsc_syntax_dir ${SOURCE_DIR}/thirdparty/libgsc)
iocod_test(gsc_syntax ${gsc_syntax_dir}/compiler.c ${gsc_syntax_dir}/library.c ${gsc_syntax_dir}/main.c
    ${gsc_syntax_dir}/parse.c ${gsc_syntax_dir}/precedence.c ${gsc_syntax_dir}/traverse.c
    ${gsc_syntax_dir}/visitor.c ${gsc_syntax_dir}/vm.c)
target_include_directories(test_gsc_syntax PRIVATE ${gsc_syntax_dir}/include)
