iocod_test(xmodel_free ${SOURCE_DIR}/renderergl2/tr_model_xanim.c
    ${SOURCE_DIR}/qcommon/xanim_file.c ${SOURCE_DIR}/qcommon/xmodel_file.c
    ${SOURCE_DIR}/qcommon/xpose.c)
target_include_directories(test_xmodel_free PRIVATE ${SOURCE_DIR}/thirdparty/SDL2/include)
