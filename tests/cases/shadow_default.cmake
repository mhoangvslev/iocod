add_test(NAME shadow_default COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${SOURCE_DIR}
    -P ${CMAKE_CURRENT_SOURCE_DIR}/test_shadow_default.cmake)
