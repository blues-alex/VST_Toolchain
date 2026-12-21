add_executable(vst3-smoke Vst3Smoke.cpp)
target_include_directories(vst3-smoke PRIVATE "${DPF_ROOT_DIR}/distrho/src" "${PROJECT_SOURCE_DIR}/shared")
target_link_libraries(vst3-smoke PRIVATE ${CMAKE_DL_LIBS})

add_executable(test-gain StereoGain.cpp)
target_include_directories(test-gain PRIVATE "${PROJECT_SOURCE_DIR}/shared")
add_test(NAME dsp.stereo-gain COMMAND test-gain)

add_executable(test-denormals ScopedNoDenormals.cpp)
target_include_directories(test-denormals PRIVATE "${DPF_ROOT_DIR}/distrho" "${PROJECT_SOURCE_DIR}/shared")
add_test(NAME dsp.scoped-no-denormals COMMAND test-denormals)
set_tests_properties(dsp.scoped-no-denormals PROPERTIES SKIP_RETURN_CODE 77)
