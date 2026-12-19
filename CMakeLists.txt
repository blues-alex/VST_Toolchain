cmake_minimum_required(VERSION 3.23)
project(AudioPlugins LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/external/DPF/dgl/src/pugl-upstream/include/pugl/pugl.h")
  message(FATAL_ERROR "Run: git submodule update --init --recursive")
endif()
add_subdirectory(external/DPF)

include(CTest)
if(BUILD_TESTING AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_subdirectory(tests)
endif()

function(add_audio_plugin name)
  set(formats vst3)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND formats jack)
  endif()
  dpf_add_plugin(${name}
    TARGETS ${formats}
    UI_TYPE opengl
    FILES_DSP Plugin.cpp ${ARGN}
    FILES_UI UI.cpp)
  target_include_directories(${name} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/shared")
  if(TARGET ${name}-jack)
    target_compile_definitions(${name}-jack PRIVATE $<$<CONFIG:Debug>:DPF_RUNTIME_TESTING>)
    set_target_properties(${name}-jack PROPERTIES EXCLUDE_FROM_ALL TRUE)
    add_custom_target(${name}-standalone DEPENDS ${name}-jack)
  endif()
  if(TARGET vst3-smoke)
    add_test(NAME ${name}.vst3 COMMAND vst3-smoke $<TARGET_FILE:${name}-vst3>)
  endif()
  install(DIRECTORY "${PROJECT_BINARY_DIR}/bin/${name}.vst3" DESTINATION . COMPONENT ${name})
endfunction()

include(cmake/Oversampling2x.cmake)

file(GLOB plugin_configs CONFIGURE_DEPENDS "plugins/*/CMakeLists.txt")
foreach(config IN LISTS plugin_configs)
  get_filename_component(plugin_dir "${config}" DIRECTORY)
  add_subdirectory("${plugin_dir}")
endforeach()
