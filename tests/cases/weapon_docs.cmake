if(Python3_Interpreter_FOUND)
    add_test(NAME weapon_docs
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_weapon_docs.py)
endif()
