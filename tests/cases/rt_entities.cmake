# The ray-traced world's sun and lamps
iocod_test(rt_entities ${SOURCE_DIR}/rtworld/rt_entities.c)
target_include_directories(test_rt_entities PRIVATE ${SOURCE_DIR}/rtworld)
