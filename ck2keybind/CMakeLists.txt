# CK2KEYBIND: the native keybind plugin loaded by CK2SE beside CK2NET and CK2UI.
# It compiles against ck2se/include/ck2se_plugin_api.h only and exports the plugin
# entry points plus the flat C ABI in include/ck2keybind_abi.h.

add_library(CK2KEYBIND SHARED
  src/ck2keybind_plugin.cpp
  src/ck2keybind_abi.cpp
  src/ck2keybind_core.cpp
  src/ck2keybind_store.cpp
  src/ck2keybind_input.cpp
  src/ck2keybind_hooks.cpp
  src/ck2keybind_dispatch.cpp
  "${CK2SE_GENERATED_DIR}/version-ck2keybind.rc"
)
ck2se_target_defaults(CK2KEYBIND)
target_compile_definitions(CK2KEYBIND PRIVATE
  CK2KEYBIND_BUILDING
  "CK2KEYBIND_PLUGIN_VERSION=${CK2SE_VERSION_PACKED}"
)
target_include_directories(CK2KEYBIND PRIVATE
  "${CK2SE_INCLUDE_DIR}"
  "${CK2SE_THIRD_PARTY_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
set_target_properties(CK2KEYBIND PROPERTIES
  OUTPUT_NAME ck2keybind
  RUNTIME_OUTPUT_DIRECTORY "${CK2SE_PLUGIN_OUT_DIR}")

# The plugin ABI harness checks the shipped DLL's version export is DATA; keep a copy
# of the exact shipped binary in the test tree, like CK2UI and CK2NET.
add_custom_command(TARGET CK2KEYBIND POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/bin/$<CONFIG>/tests/abi"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "$<TARGET_FILE:CK2KEYBIND>" "${CMAKE_BINARY_DIR}/bin/$<CONFIG>/tests/abi/ck2keybind.dll"
  COMMENT "Copying the shipped ck2keybind.dll to the ABI fixture directory")

add_executable(ck2keybind_core_test
  test/ck2keybind_core_test.cpp
  src/ck2keybind_core.cpp
  src/ck2keybind_store.cpp
  src/ck2keybind_input.cpp
)
ck2se_target_defaults(ck2keybind_core_test)
target_include_directories(ck2keybind_core_test PRIVATE
  "${CK2SE_INCLUDE_DIR}"
  "${CK2SE_THIRD_PARTY_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
set_target_properties(ck2keybind_core_test PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CK2SE_TEST_OUT_DIR}")
add_test(NAME ck2keybind_core_test COMMAND "$<TARGET_FILE:ck2keybind_core_test>")
set_tests_properties(ck2keybind_core_test PROPERTIES WORKING_DIRECTORY "${CMAKE_BINARY_DIR}")

add_executable(ck2keybind_plugin_test
  test/ck2keybind_plugin_test.cpp
)
ck2se_target_defaults(ck2keybind_plugin_test)
target_include_directories(ck2keybind_plugin_test PRIVATE
  "${CK2SE_INCLUDE_DIR}"
  "${CK2SE_THIRD_PARTY_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
set_target_properties(ck2keybind_plugin_test PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CK2SE_TEST_OUT_DIR}")
add_test(NAME ck2keybind_plugin_test
  COMMAND "$<TARGET_FILE:ck2keybind_plugin_test>" "$<TARGET_FILE:CK2KEYBIND>")
set_tests_properties(ck2keybind_plugin_test PROPERTIES WORKING_DIRECTORY "${CMAKE_BINARY_DIR}")
