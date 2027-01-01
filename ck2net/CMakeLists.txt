# Native part of ck2net: the ck2net.dll plugin, the console harness that proves
# the managed host without the game, and the hermetic native stand-in package
# it loads. The managed (dotnet) projects are built outside CMake.
if(CK2SE_NETHOST_DIR)
  set(CK2NET_HOST_OUT_DIR "${CMAKE_BINARY_DIR}/bin/$<CONFIG>/ck2net")

  # ck2net.dll: the native host of the C# scripting layer, loaded by CK2SE as a
  # core plugin. The harness-only fixtures and the test seam never enter the
  # shipped DLL.
  add_library(CK2NET SHARED
    ${CK2NET_PLUGIN_SOURCES}
    ${CK2NET_CLAUSE_SOURCES}
    "${CK2SE_CORE_DIR}/registry_gate.cpp"
    "${CK2SE_GENERATED_DIR}/version-ck2net.rc")
  ck2se_target_defaults(CK2NET)
  target_compile_definitions(CK2NET PRIVATE CK2NET_PLUGIN_VERSION=${CK2SE_VERSION_PACKED})
  target_include_directories(CK2NET PRIVATE
    ${CK2SE_INCLUDE_DIR}
    ${CK2SE_CORE_DIR}
    ${CK2SE_THIRD_PARTY_DIR}
    ${CK2NET_NATIVE_DIR}
    ${CK2NET_NATIVE_DIR}/gen
    ${CK2SE_NETHOST_DIR}
  )
  set_target_properties(CK2NET PROPERTIES
    OUTPUT_NAME ck2net
    RUNTIME_OUTPUT_DIRECTORY "${CK2SE_PLUGIN_OUT_DIR}")
  target_link_libraries(CK2NET PRIVATE windowscodecs ole32)

  # The ABI harness checks the shipped plugin's version export is DATA; keep a
  # copy of the exact shipped DLL in the test tree.
  add_custom_command(TARGET CK2NET POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/bin/$<CONFIG>/tests/abi"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "$<TARGET_FILE:CK2NET>" "${CMAKE_BINARY_DIR}/bin/$<CONFIG>/tests/abi/ck2net.dll"
    COMMENT "Copying the shipped ck2net.dll to the ABI fixture directory")

  add_executable(test-host
    Host/test-host/main.cpp
    Host/native/ck2net_clause.cpp
    Host/native/ck2net_base.cpp
    Host/native/ck2net_base_fixture.cpp
    Host/native/ck2net_modifier.cpp
    Host/native/ck2net_modifier_fixture.cpp
    Host/native/ck2net_modifier_provider.cpp
    Host/native/ck2net_modifier_provider_fixture.cpp
    Host/native/ck2net_modifier_source.cpp
    Host/native/ck2net_modifier_source_fixture.cpp
    Host/native/ck2net_modifier_invalidate.cpp
    Host/native/ck2net_modifier_invalidate_fixture.cpp
    Host/native/gen/ck2net_base_table.g.cpp
  )
  ck2se_target_defaults(test-host)
  target_include_directories(test-host PRIVATE
    ${CK2SE_NETHOST_DIR}
    ${CK2NET_NATIVE_DIR}
    ${CK2NET_NATIVE_DIR}/gen
    "${CMAKE_CURRENT_SOURCE_DIR}/../ck2ui/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../ck2keybind/include"
  )
  set_target_properties(test-host PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CK2NET_HOST_OUT_DIR}")
  target_link_libraries(test-host PRIVATE
    "${CK2SE_NETHOST_DIR}/nethost.lib"
    ws2_32
    iphlpapi
    windowscodecs
    ole32
  )
  add_custom_command(TARGET test-host POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CK2SE_NETHOST_DIR}/nethost.dll"
      "$<TARGET_FILE_DIR:test-host>/nethost.dll"
    COMMENT "Copying nethost.dll beside test-host.exe"
  )

  add_library(ck2net_standin SHARED Host/test-mods/Standin/standin.cpp)
  ck2se_target_defaults(ck2net_standin)
  set_target_properties(ck2net_standin PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CK2NET_HOST_OUT_DIR}/managed")

  # Test-only CK2UI ABI stand-in for the managed UI bridge fixtures; renamed to
  # ck2ui.dll beside the test host assembly by `ck2se host --run`.
  add_library(ck2ui_standin SHARED Host/test-mods/Ui/ck2ui_standin.cpp)
  ck2se_target_defaults(ck2ui_standin)
  target_compile_definitions(ck2ui_standin PRIVATE CK2UI_BUILDING)
  target_include_directories(ck2ui_standin PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../ck2ui/include")
  set_target_properties(ck2ui_standin PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CK2NET_HOST_OUT_DIR}/managed")

  # Missing Ck2ui_GetApi export fixture: same stand-in without the table export.
  add_library(ck2ui_standin_nogetapi SHARED Host/test-mods/Ui/ck2ui_standin.cpp)
  ck2se_target_defaults(ck2ui_standin_nogetapi)
  target_compile_definitions(ck2ui_standin_nogetapi PRIVATE CK2UI_BUILDING CK2UI_STANDIN_NO_GETAPI)
  target_include_directories(ck2ui_standin_nogetapi PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../ck2ui/include")
  set_target_properties(ck2ui_standin_nogetapi PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CK2NET_HOST_OUT_DIR}/managed")

  # Test-only CK2KEYBIND ABI stand-in for the managed keybind bridge fixtures.
  add_library(ck2keybind_standin SHARED Host/test-mods/Keybind/ck2keybind_standin.cpp)
  ck2se_target_defaults(ck2keybind_standin)
  target_compile_definitions(ck2keybind_standin PRIVATE CK2KEYBIND_BUILDING _CRT_SECURE_NO_WARNINGS)
  target_include_directories(ck2keybind_standin PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../ck2keybind/include")
  set_target_properties(ck2keybind_standin PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CK2NET_HOST_OUT_DIR}/managed")

  # Missing Ck2keybind_GetApi export fixture: same stand-in without the table export.
  add_library(ck2keybind_standin_nogetapi SHARED Host/test-mods/Keybind/ck2keybind_standin.cpp)
  ck2se_target_defaults(ck2keybind_standin_nogetapi)
  target_compile_definitions(ck2keybind_standin_nogetapi PRIVATE
    CK2KEYBIND_BUILDING CK2KEYBIND_STANDIN_NO_GETAPI _CRT_SECURE_NO_WARNINGS)
  target_include_directories(ck2keybind_standin_nogetapi PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../ck2keybind/include")
  set_target_properties(ck2keybind_standin_nogetapi PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CK2NET_HOST_OUT_DIR}/managed")
endif()
