# CK2UI: the native web UI plugin (WebView2 host) loaded by CK2SE beside CK2NET.
# It compiles against ck2se/include/ck2se_plugin_api.h only and exports the plugin
# entry points plus the flat C ABI in include/ck2ui_abi.h.

# Pinned WebView2 native SDK (NuGet Microsoft.Web.WebView2). Fetched once from
# nuget.org into build/third_party/webview2, SHA-256 verified and reused offline.
set(CK2UI_WEBVIEW2_VERSION "1.0.4402.50")
set(CK2UI_WEBVIEW2_SHA256 "ce932a5fc2e49a050839434eec3d31f8ff0b7cb8e2ffcc79cb541b256f4b1f2b")
set(CK2UI_WEBVIEW2_CACHE_DIR "${CMAKE_BINARY_DIR}/third_party/webview2" CACHE PATH
  "Cache folder for the pinned WebView2 SDK nupkg and its extraction")
set(CK2UI_WEBVIEW2_ROOT "${CK2UI_WEBVIEW2_CACHE_DIR}/${CK2UI_WEBVIEW2_VERSION}")
set(CK2UI_WEBVIEW2_INCLUDE_DIR "${CK2UI_WEBVIEW2_ROOT}/build/native/include")
set(CK2UI_WEBVIEW2_LOADER_LIB "${CK2UI_WEBVIEW2_ROOT}/build/native/x64/WebView2LoaderStatic.lib")

if(NOT EXISTS "${CK2UI_WEBVIEW2_INCLUDE_DIR}/WebView2.h" OR
   NOT EXISTS "${CK2UI_WEBVIEW2_LOADER_LIB}")
  set(CK2UI_WEBVIEW2_ARCHIVE "${CK2UI_WEBVIEW2_CACHE_DIR}/${CK2UI_WEBVIEW2_VERSION}.nupkg")
  set(CK2UI_WEBVIEW2_URL
    "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/${CK2UI_WEBVIEW2_VERSION}/microsoft.web.webview2.${CK2UI_WEBVIEW2_VERSION}.nupkg")
  if(EXISTS "${CK2UI_WEBVIEW2_ARCHIVE}")
    file(SHA256 "${CK2UI_WEBVIEW2_ARCHIVE}" _ck2ui_webview2_cached_hash)
    if(NOT _ck2ui_webview2_cached_hash STREQUAL CK2UI_WEBVIEW2_SHA256)
      message(STATUS "ck2ui: cached WebView2 SDK archive hash differs; refetching")
      file(REMOVE "${CK2UI_WEBVIEW2_ARCHIVE}")
    endif()
  endif()
  if(NOT EXISTS "${CK2UI_WEBVIEW2_ARCHIVE}")
    file(MAKE_DIRECTORY "${CK2UI_WEBVIEW2_CACHE_DIR}")
    message(STATUS "ck2ui: fetching WebView2 SDK ${CK2UI_WEBVIEW2_VERSION} from nuget.org")
    file(DOWNLOAD "${CK2UI_WEBVIEW2_URL}" "${CK2UI_WEBVIEW2_ARCHIVE}"
      EXPECTED_HASH "SHA256=${CK2UI_WEBVIEW2_SHA256}"
      TLS_VERIFY ON
      INACTIVITY_TIMEOUT 60
      STATUS _ck2ui_webview2_status)
    list(GET _ck2ui_webview2_status 0 _ck2ui_webview2_code)
    list(GET _ck2ui_webview2_status 1 _ck2ui_webview2_text)
    if(NOT _ck2ui_webview2_code EQUAL 0 OR NOT EXISTS "${CK2UI_WEBVIEW2_ARCHIVE}")
      file(REMOVE "${CK2UI_WEBVIEW2_ARCHIVE}")
      message(FATAL_ERROR
        "ck2ui: could not fetch the pinned WebView2 SDK ${CK2UI_WEBVIEW2_VERSION} "
        "(status ${_ck2ui_webview2_code}: ${_ck2ui_webview2_text}). Put the verified nupkg at "
        "'${CK2UI_WEBVIEW2_ARCHIVE}' (SHA-256 ${CK2UI_WEBVIEW2_SHA256}) and reconfigure.")
    endif()
  endif()
  file(REMOVE_RECURSE "${CK2UI_WEBVIEW2_ROOT}")
  file(ARCHIVE_EXTRACT INPUT "${CK2UI_WEBVIEW2_ARCHIVE}" DESTINATION "${CK2UI_WEBVIEW2_ROOT}")
  if(NOT EXISTS "${CK2UI_WEBVIEW2_INCLUDE_DIR}/WebView2.h" OR
     NOT EXISTS "${CK2UI_WEBVIEW2_LOADER_LIB}")
    message(FATAL_ERROR
      "ck2ui: extracted WebView2 SDK is missing WebView2.h or WebView2LoaderStatic.lib under "
      "'${CK2UI_WEBVIEW2_ROOT}'.")
  endif()
endif()

# C++/WinRT headers come from the installed Windows SDK (cppwinrt\winrt).
set(CK2UI_WINRT_INCLUDE_DIR "" CACHE PATH
  "Windows SDK C++/WinRT include folder (default: discovered from the installed SDK)")
if(NOT CK2UI_WINRT_INCLUDE_DIR)
  set(_ck2ui_sdk_roots "")
  if(DEFINED ENV{WindowsSdkDir})
    file(TO_CMAKE_PATH "$ENV{WindowsSdkDir}/Include" _ck2ui_sdk_root)
    list(APPEND _ck2ui_sdk_roots "${_ck2ui_sdk_root}")
  endif()
  list(APPEND _ck2ui_sdk_roots
    "C:/Program Files (x86)/Windows Kits/10/Include"
    "C:/Program Files/Windows Kits/10/Include")
  foreach(_ck2ui_sdk_root IN LISTS _ck2ui_sdk_roots)
    if(NOT EXISTS "${_ck2ui_sdk_root}")
      continue()
    endif()
    set(_ck2ui_sdk_versions "")
    if(CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION)
      list(APPEND _ck2ui_sdk_versions
        "${_ck2ui_sdk_root}/${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}")
    endif()
    file(GLOB _ck2ui_sdk_found LIST_DIRECTORIES true "${_ck2ui_sdk_root}/*")
    list(SORT _ck2ui_sdk_found COMPARE NATURAL ORDER DESCENDING)
    list(APPEND _ck2ui_sdk_versions ${_ck2ui_sdk_found})
    foreach(_ck2ui_sdk_version IN LISTS _ck2ui_sdk_versions)
      if(EXISTS "${_ck2ui_sdk_version}/cppwinrt/winrt/windows.graphics.capture.h" AND
         EXISTS "${_ck2ui_sdk_version}/cppwinrt/winrt/base.h")
        set(CK2UI_WINRT_INCLUDE_DIR "${_ck2ui_sdk_version}/cppwinrt")
        break()
      endif()
    endforeach()
    if(CK2UI_WINRT_INCLUDE_DIR)
      break()
    endif()
  endforeach()
endif()
if(NOT CK2UI_WINRT_INCLUDE_DIR)
  message(FATAL_ERROR
    "ck2ui: Windows SDK C++/WinRT headers (cppwinrt/winrt/windows.graphics.capture.h) were "
    "not found under the installed Windows Kits; install the Windows SDK component from the "
    "Visual Studio 2022 installer or pass -DCK2UI_WINRT_INCLUDE_DIR=<...>\\cppwinrt.")
endif()
message(STATUS "ck2ui: WebView2 SDK ${CK2UI_WEBVIEW2_VERSION} at ${CK2UI_WEBVIEW2_ROOT}")
message(STATUS "ck2ui: C++/WinRT headers at ${CK2UI_WINRT_INCLUDE_DIR}")

add_library(CK2UI SHARED
  src/ck2ui_plugin.cpp
  src/ck2ui_abi.cpp
  src/ck2ui_engine.cpp
  src/ck2ui_core.cpp
  src/ck2ui_browser.cpp
  src/ck2ui_render.cpp
  src/ck2ui_input.cpp
  "${CK2SE_GENERATED_DIR}/version-ck2ui.rc"
)
ck2se_target_defaults(CK2UI)
target_compile_definitions(CK2UI PRIVATE
  CK2UI_BUILDING
  "CK2UI_PLUGIN_VERSION=${CK2SE_VERSION_PACKED}"
)
target_include_directories(CK2UI PRIVATE
  "${CK2SE_INCLUDE_DIR}"
  "${CK2SE_THIRD_PARTY_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_include_directories(CK2UI SYSTEM PRIVATE
  "${CK2UI_WEBVIEW2_INCLUDE_DIR}"
  "${CK2UI_WINRT_INCLUDE_DIR}"
)
set_target_properties(CK2UI PROPERTIES
  OUTPUT_NAME ck2ui
  RUNTIME_OUTPUT_DIRECTORY "${CK2SE_PLUGIN_OUT_DIR}")
target_link_libraries(CK2UI PRIVATE
  "${CK2UI_WEBVIEW2_LOADER_LIB}"
  d3d9
  d3d11
  dxgi
  windowsapp
  gdi32
  ole32
  oleaut32
  user32
  advapi32
  version
)

# The plugin ABI harness checks the shipped DLL's version export is DATA; keep a copy
# of the exact shipped binary in the test tree, like CK2NET.
add_custom_command(TARGET CK2UI POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/bin/$<CONFIG>/tests/abi"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "$<TARGET_FILE:CK2UI>" "${CMAKE_BINARY_DIR}/bin/$<CONFIG>/tests/abi/ck2ui.dll"
  COMMENT "Copying the shipped ck2ui.dll to the ABI fixture directory")

add_executable(ck2ui_plugin_test
  test/ck2ui_plugin_test.cpp
  src/ck2ui_core.cpp
)
ck2se_target_defaults(ck2ui_plugin_test)
target_include_directories(ck2ui_plugin_test PRIVATE
  "${CK2SE_INCLUDE_DIR}"
  "${CK2SE_THIRD_PARTY_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
set_target_properties(ck2ui_plugin_test PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CK2SE_TEST_OUT_DIR}")
add_test(NAME ck2ui_plugin_test
  COMMAND "$<TARGET_FILE:ck2ui_plugin_test>" "$<TARGET_FILE:CK2UI>")
set_tests_properties(ck2ui_plugin_test PROPERTIES WORKING_DIRECTORY "${CMAKE_BINARY_DIR}")
