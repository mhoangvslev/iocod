iocod_test(weather ${SOURCE_DIR}/qcommon/bg_weather.c ${SOURCE_DIR}/rtworld/rt_weather.c)
target_include_directories(test_weather PRIVATE ${SOURCE_DIR}/rtworld)
