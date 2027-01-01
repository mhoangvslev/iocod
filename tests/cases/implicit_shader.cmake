iocod_test(implicit_shader ${SOURCE_DIR}/renderergl2/tr_implicit.c)
target_include_directories(test_implicit_shader PRIVATE ${SOURCE_DIR}/thirdparty/SDL2-2.32.8/include)
target_compile_definitions(test_implicit_shader PRIVATE USE_INTERNAL_SDL_HEADERS)
