# ENGINEFIXES: the native engine fixes plugin loaded by CK2SE beside CK2NET and CK2UI.
# It compiles against ck2se/include/ck2se_plugin_api.h only and exports the plugin
# entry points.

add_library(ENGINEFIXES SHARED
  src/enginefixes_plugin.cpp
  src/enginefixes_config.cpp
  "${CK2SE_GENERATED_DIR}/version-enginefixes.rc"
)
ck2se_target_defaults(ENGINEFIXES)
target_compile_definitions(ENGINEFIXES PRIVATE
  "ENGINEFIXES_PLUGIN_VERSION=${CK2SE_VERSION_PACKED}"
)
target_include_directories(ENGINEFIXES PRIVATE
  "${CK2SE_INCLUDE_DIR}"
  "${CK2SE_THIRD_PARTY_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
set_target_properties(ENGINEFIXES PROPERTIES
  OUTPUT_NAME enginefixes
  RUNTIME_OUTPUT_DIRECTORY "${CK2SE_PLUGIN_OUT_DIR}"
)

# The plugin ABI harness checks the shipped DLL's version export is DATA; keep a copy
# of the exact shipped binary in the test tree, like CK2UI and CK2NET.
add_custom_command(TARGET ENGINEFIXES POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/bin/$<CONFIG>/tests/abi"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "$<TARGET_FILE:ENGINEFIXES>" "${CMAKE_BINARY_DIR}/bin/$<CONFIG>/tests/abi/enginefixes.dll"
  COMMENT "Copying the shipped enginefixes.dll to the ABI fixture directory")

add_executable(enginefixes_core_test
  test/enginefixes_core_test.cpp
  src/enginefixes_config.cpp
)
ck2se_target_defaults(enginefixes_core_test)
target_include_directories(enginefixes_core_test PRIVATE
  "${CK2SE_INCLUDE_DIR}"
  "${CK2SE_THIRD_PARTY_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
set_target_properties(enginefixes_core_test PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CK2SE_TEST_OUT_DIR}")
add_test(NAME enginefixes_core_test COMMAND "$<TARGET_FILE:enginefixes_core_test>")
set_tests_properties(enginefixes_core_test PROPERTIES WORKING_DIRECTORY "${CMAKE_BINARY_DIR}")

add_library(enginefixes_fake_sdl SHARED
  test/fake_sdl2.cpp
)
ck2se_target_defaults(enginefixes_fake_sdl)
set_target_properties(enginefixes_fake_sdl PROPERTIES
  OUTPUT_NAME SDL2
  RUNTIME_OUTPUT_DIRECTORY "${CK2SE_TEST_OUT_DIR}"
)

add_executable(enginefixes_plugin_test
  test/enginefixes_plugin_test.cpp
)
add_dependencies(enginefixes_plugin_test enginefixes_fake_sdl)
ck2se_target_defaults(enginefixes_plugin_test)
target_include_directories(enginefixes_plugin_test PRIVATE
  "${CK2SE_INCLUDE_DIR}"
  "${CK2SE_THIRD_PARTY_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
set_target_properties(enginefixes_plugin_test PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CK2SE_TEST_OUT_DIR}")
add_test(NAME enginefixes_plugin_test
  COMMAND "$<TARGET_FILE:enginefixes_plugin_test>" "$<TARGET_FILE:ENGINEFIXES>")
set_tests_properties(enginefixes_plugin_test PROPERTIES WORKING_DIRECTORY "${CMAKE_BINARY_DIR}")
