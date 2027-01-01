cmake_minimum_required(VERSION 3.21)

# One version source: the repository-root VERSION file. ck2se --version passes
# -DCK2SE_VERSION=<version> to override it for a release/package build.
set(CK2SE_VERSION "" CACHE STRING "Release version (default: the repository VERSION file)")
if(NOT CK2SE_VERSION)
  set(_ck2se_version_file "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
  if(NOT EXISTS "${_ck2se_version_file}")
    message(FATAL_ERROR "VERSION file not found at '${_ck2se_version_file}'.")
  endif()
  file(STRINGS "${_ck2se_version_file}" CK2SE_VERSION LIMIT_COUNT 1)
endif()
string(STRIP "${CK2SE_VERSION}" CK2SE_VERSION)
if(NOT CK2SE_VERSION)
  message(FATAL_ERROR "CK2SE_VERSION is empty; put a version in VERSION or pass -DCK2SE_VERSION=<version>.")
endif()
string(REGEX MATCH "^[0-9]+(\\.[0-9]+)*" CK2SE_VERSION_NUMERIC "${CK2SE_VERSION}")
if(NOT CK2SE_VERSION_NUMERIC)
  message(FATAL_ERROR
    "CK2SE_VERSION '${CK2SE_VERSION}' must start with a numeric major[.minor[.patch[.tweak]]] version.")
endif()

# project() sets the project-name_VERSION variable to the numeric VERSION
# argument, clobbering the full release string. Hold it aside and restore it,
# and fail if the two ever drift apart.
set(_CK2SE_RELEASE_VERSION "${CK2SE_VERSION}")
project(CK2SE VERSION ${CK2SE_VERSION_NUMERIC} LANGUAGES CXX)
if(NOT CK2SE_VERSION STREQUAL PROJECT_VERSION OR NOT PROJECT_VERSION STREQUAL CK2SE_VERSION_NUMERIC)
  message(FATAL_ERROR
    "CK2SE_VERSION '${CK2SE_VERSION}' after project() is not the numeric project version '${PROJECT_VERSION}'.")
endif()
set(CK2SE_VERSION "${_CK2SE_RELEASE_VERSION}")
string(FIND "${CK2SE_VERSION}" "${CK2SE_VERSION_NUMERIC}" _ck2se_numeric_pos)
if(NOT _ck2se_numeric_pos EQUAL 0 OR NOT CK2SE_VERSION STREQUAL _CK2SE_RELEASE_VERSION)
  message(FATAL_ERROR
    "CK2SE_VERSION '${CK2SE_VERSION}' drifted from the release version '${_CK2SE_RELEASE_VERSION}'.")
endif()

if(NOT MSVC)
  message(FATAL_ERROR "CK2SE builds with MSVC only (Windows x64, C++20, static CRT).")
endif()

enable_language(RC)

foreach(_part MAJOR MINOR PATCH TWEAK)
  set(CK2SE_VERSION_${_part} "${PROJECT_VERSION_${_part}}")
  if(CK2SE_VERSION_${_part} STREQUAL "")
    set(CK2SE_VERSION_${_part} 0)
  endif()
  if(NOT CK2SE_VERSION_${_part} MATCHES "^[0-9]+$" OR CK2SE_VERSION_${_part} GREATER 255)
    message(FATAL_ERROR
      "CK2SE_VERSION '${CK2SE_VERSION}' numeric component ${_part} must be 0..255 for the packed plugin version.")
  endif()
endforeach()
math(EXPR CK2SE_VERSION_PACKED
  "(${CK2SE_VERSION_MAJOR} << 24) + (${CK2SE_VERSION_MINOR} << 16) + (${CK2SE_VERSION_PATCH} << 8) + ${CK2SE_VERSION_TWEAK}")
message(STATUS "CK2SE version: ${CK2SE_VERSION} (numeric ${CK2SE_VERSION_NUMERIC}, packed ${CK2SE_VERSION_PACKED})")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# /MT static CRT (debug CRT in Debug).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# The engine ABI uses the release MSVC std::string layout; keep Debug builds
# ABI-compatible (and the CK2NET static asserts satisfied) by disabling STL
# iterator debugging in Debug. Drop /RTC1, which is incompatible with the /Od
# stack-layout tests and absent from the historical test flags.
add_compile_definitions("$<$<CONFIG:Debug>:_ITERATOR_DEBUG_LEVEL=0>")
string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}" CACHE STRING "Flags used by the CXX compiler during DEBUG builds." FORCE)

# No incremental-link thunks in Debug: fault-site tests expect a function's
# address to be its own code, not an ILT jump.
add_link_options("$<$<CONFIG:Debug>:/INCREMENTAL:NO>")

# Output layout: build/bin/<Config>/ (shipped artifacts) and
# build/bin/<Config>/tests/ (native test executables and fixtures).
set(CK2SE_OUT_DIR "${CMAKE_BINARY_DIR}/bin/$<CONFIG>")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CK2SE_OUT_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CK2SE_OUT_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/$<CONFIG>")

set(CK2SE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/ck2se")
set(CK2SE_INCLUDE_DIR "${CK2SE_DIR}/include")
set(CK2SE_CORE_DIR "${CK2SE_DIR}/core")
set(CK2SE_EXAMPLES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/examples")
set(CK2SE_TEST_SRC_DIR "${CK2SE_DIR}/test")
set(CK2SE_THIRD_PARTY_DIR "${CK2SE_DIR}/third_party")
set(CK2SE_TEST_OUT_DIR "${CMAKE_BINARY_DIR}/bin/$<CONFIG>/tests")
set(CK2NET_DIR "${CMAKE_CURRENT_SOURCE_DIR}/ck2net")
set(CK2NET_NATIVE_DIR "${CK2NET_DIR}/Host/native")
set(CK2NET_PLUGIN_DIR "${CK2NET_DIR}/Plugin")
set(CK2SE_PLUGIN_OUT_DIR "${CK2SE_OUT_DIR}/plugins")
set(CK2AL_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/ck2al/include")

set(CK2SE_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${CK2SE_GENERATED_DIR}")
set(CK2SE_RC_FILETYPE "VFT_APP")
set(CK2SE_RC_DESCRIPTION "CK2SE launcher")
set(CK2SE_RC_INTERNAL "CK2SE")
set(CK2SE_RC_ORIGINAL "CK2SE.exe")
configure_file("${CK2SE_DIR}/version.rc.in" "${CK2SE_GENERATED_DIR}/version-launcher.rc" @ONLY)
set(CK2SE_RC_FILETYPE "VFT_DLL")
set(CK2SE_RC_DESCRIPTION "CK2SE core")
set(CK2SE_RC_ORIGINAL "ck2se.dll")
configure_file("${CK2SE_DIR}/version.rc.in" "${CK2SE_GENERATED_DIR}/version-core.rc" @ONLY)
set(CK2SE_RC_DESCRIPTION "CK2NET plugin")
set(CK2SE_RC_INTERNAL "CK2NET")
set(CK2SE_RC_ORIGINAL "ck2net.dll")
configure_file("${CK2SE_DIR}/version.rc.in" "${CK2SE_GENERATED_DIR}/version-ck2net.rc" @ONLY)
set(CK2SE_RC_DESCRIPTION "CK2UI web UI plugin")
set(CK2SE_RC_INTERNAL "CK2UI")
set(CK2SE_RC_ORIGINAL "ck2ui.dll")
configure_file("${CK2SE_DIR}/version.rc.in" "${CK2SE_GENERATED_DIR}/version-ck2ui.rc" @ONLY)
set(CK2SE_RC_DESCRIPTION "EngineFixes plugin")
set(CK2SE_RC_INTERNAL "enginefixes")
set(CK2SE_RC_ORIGINAL "enginefixes.dll")
configure_file("${CK2SE_DIR}/version.rc.in" "${CK2SE_GENERATED_DIR}/version-enginefixes.rc" @ONLY)
set(CK2SE_RC_DESCRIPTION "CK2Keybind plugin")
set(CK2SE_RC_INTERNAL "CK2KEYBIND")
set(CK2SE_RC_ORIGINAL "ck2keybind.dll")
configure_file("${CK2SE_DIR}/version.rc.in" "${CK2SE_GENERATED_DIR}/version-ck2keybind.rc" @ONLY)

if(NOT EXISTS "${CK2AL_INCLUDE_DIR}/ck2al.hpp")
  message(FATAL_ERROR
    "ck2al.hpp not found at '${CK2AL_INCLUDE_DIR}'; the address library header is in ck2al/include.")
endif()

# The .NET host pack carries hostfxr.h (compiled against by ck2net.dll) and
# nethost.h/nethost.lib/nethost.dll (linked by the ck2net native test host).
# Override discovery with -DCK2NET_NETHOST_DIR=<dir>.
set(CK2NET_NETHOST_DIR "" CACHE PATH
  "Directory holding hostfxr.h, nethost.h, nethost.lib and nethost.dll")
set(CK2SE_NETHOST_DIR "${CK2NET_NETHOST_DIR}")
if(NOT CK2SE_NETHOST_DIR)
  find_program(CK2SE_DOTNET_EXE NAMES dotnet
    HINTS "$ENV{DOTNET_ROOT}" "$ENV{ProgramFiles}/dotnet" "$ENV{ProgramW6432}/dotnet")
  if(CK2SE_DOTNET_EXE)
    get_filename_component(_dotnet_root "${CK2SE_DOTNET_EXE}" DIRECTORY)
    set(_host_pack_root "${_dotnet_root}/packs/Microsoft.NETCore.App.Host.win-x64")
    if(EXISTS "${_host_pack_root}")
      file(GLOB _host_pack_versions LIST_DIRECTORIES true "${_host_pack_root}/*")
      list(SORT _host_pack_versions COMPARE NATURAL ORDER DESCENDING)
      foreach(_version_dir IN LISTS _host_pack_versions)
        set(_candidate "${_version_dir}/runtimes/win-x64/native")
        if(EXISTS "${_candidate}/hostfxr.h"
           AND EXISTS "${_candidate}/nethost.h"
           AND EXISTS "${_candidate}/nethost.lib"
           AND EXISTS "${_candidate}/nethost.dll")
          set(CK2SE_NETHOST_DIR "${_candidate}")
          break()
        endif()
      endforeach()
    endif()
  endif()
endif()
if(CK2SE_NETHOST_DIR)
  message(STATUS "ck2net: .NET host pack at ${CK2SE_NETHOST_DIR}")
else()
  message(WARNING
    "ck2net: hostfxr.h, nethost.h, nethost.lib and nethost.dll not found in the .NET host "
    "pack; ck2net.dll and the native test hosts are skipped. Pass -DCK2NET_NETHOST_DIR=<dir> "
    "(the runtimes/win-x64/native folder of a Microsoft.NETCore.App.Host.win-x64 pack).")
endif()

set(CK2NET_PLUGIN_SOURCES "")
set(CK2NET_CLAUSE_SOURCES "")
if(CK2SE_NETHOST_DIR)
  file(GLOB CK2NET_PLUGIN_SOURCES CONFIGURE_DEPENDS "${CK2NET_PLUGIN_DIR}/*.cpp")
  list(FILTER CK2NET_PLUGIN_SOURCES EXCLUDE REGEX "ck2net_test_seam\\.cpp$")
  file(GLOB CK2NET_CLAUSE_SOURCES CONFIGURE_DEPENDS "${CK2NET_NATIVE_DIR}/*.cpp")
  list(FILTER CK2NET_CLAUSE_SOURCES EXCLUDE REGEX "(ck2net_base_fixture|ck2net_content_fixture|ck2net_modifier_fixture|ck2net_modifier_provider_fixture|ck2net_modifier_source_fixture|ck2net_modifier_invalidate_fixture)\\.cpp$")

  if(NOT EXISTS "${CK2NET_PLUGIN_DIR}/ck2net_test_seam.cpp")
    message(FATAL_ERROR "ck2net: ck2net_test_seam.cpp is missing from ${CK2NET_PLUGIN_DIR}")
  endif()
  foreach(_fixture ck2net_base_fixture.cpp ck2net_content_fixture.cpp ck2net_modifier_fixture.cpp ck2net_modifier_provider_fixture.cpp ck2net_modifier_source_fixture.cpp ck2net_modifier_invalidate_fixture.cpp)
    if(NOT EXISTS "${CK2NET_NATIVE_DIR}/${_fixture}")
      message(FATAL_ERROR "ck2net: exclusion names a missing source: ${_fixture}")
    endif()
  endforeach()
endif()

# The CTest fixture setup and launcher process checks run the ck2se CLI
# directly (plugin-fixtures and launcher-process-test); the shim and build
# stage put it here.
set(CK2SE_CLI_EXE "${CMAKE_CURRENT_SOURCE_DIR}/tools/Ck2se/Build/bin/Release/net10.0/ck2se.exe"
  CACHE FILEPATH "ck2se CLI executable used by the CTest helper commands")

# Common flags for every native target.
function(ck2se_target_std target)
  target_compile_features(${target} PRIVATE cxx_std_20)
  target_compile_options(${target} PRIVATE /W4 /EHsc)
endfunction()

function(ck2se_target_defaults target)
  ck2se_target_std(${target})
  target_compile_definitions(${target} PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
endfunction()

enable_testing()

add_subdirectory(ck2se)
add_subdirectory(ck2net)
add_subdirectory(ck2ui)
add_subdirectory(enginefixes)
add_subdirectory(ck2keybind)

# CK2AL resolver harness. It reads a game executable at run time, so it is a
# build target only and is not registered with CTest.
add_executable(ck2al_resolve_test ck2al/gen/test/resolve_test.cpp)
set_target_properties(ck2al_resolve_test PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CK2SE_TEST_OUT_DIR}")
ck2se_target_std(ck2al_resolve_test)
target_include_directories(ck2al_resolve_test PRIVATE "${CK2AL_INCLUDE_DIR}")
target_compile_options(ck2al_resolve_test PRIVATE /permissive- /WX)
