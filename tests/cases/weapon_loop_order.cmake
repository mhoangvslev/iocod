if(Python3_Interpreter_FOUND)
    add_test(NAME weapon_loop_order
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_weapon_loop_order.py)
endif()
