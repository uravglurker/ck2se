# Core sources that do not define the DLL entry point and that the game-free
# harnesses link as well. A static library so they build once.
add_library(ck2se_core_base STATIC
  core/log.cpp
  core/host_image.cpp
  core/user_directory.cpp
  core/event_bus.cpp
  core/plugin_loader.cpp
  core/plugin_discovery.cpp
  core/plugin_load.cpp
  core/registry_gate.cpp
  core/config.cpp
  core/hook_decode.cpp
  core/hook.cpp
  core/hook_pool.cpp
  core/hook_guard.cpp
  core/save_hook.cpp
)
ck2se_target_defaults(ck2se_core_base)
target_include_directories(ck2se_core_base PUBLIC
  ${CK2SE_INCLUDE_DIR}
  ${CK2SE_CORE_DIR}
  ${CK2SE_THIRD_PARTY_DIR}
  ${CK2AL_INCLUDE_DIR}
)

# CK2SE.dll: the injected core.
add_library(CK2SE SHARED
  core/dllmain.cpp
  core/init.cpp
  core/init_signal.cpp
  core/al_probe.cpp
  "${CK2SE_GENERATED_DIR}/version-core.rc"
)
ck2se_target_defaults(CK2SE)
target_compile_definitions(CK2SE PRIVATE "CK2SE_VERSION_STR=\"${CK2SE_VERSION}\"")
target_link_libraries(CK2SE PRIVATE ck2se_core_base bcrypt kernel32 user32 shell32)

# CK2SE.exe: the launcher. It shares the init-signal handshake with the core.
add_executable(CK2SE_Loader WIN32
  loader/main.cpp
  core/init_signal.cpp
  "${CK2SE_GENERATED_DIR}/version-launcher.rc"
)
set_target_properties(CK2SE_Loader PROPERTIES OUTPUT_NAME CK2SE)
ck2se_target_defaults(CK2SE_Loader)
target_compile_definitions(CK2SE_Loader PRIVATE "CK2SE_VERSION_WSTR=L\"${CK2SE_VERSION}\"")
target_include_directories(CK2SE_Loader PRIVATE
  ${CK2SE_INCLUDE_DIR}
  ${CK2SE_CORE_DIR}
  ${CK2SE_THIRD_PARTY_DIR}
)
target_link_options(CK2SE_Loader PRIVATE /ENTRY:wWinMainCRTStartup)
target_link_libraries(CK2SE_Loader PRIVATE user32 shell32 comdlg32 advapi32)

function(ck2se_add_plugin target out_dir)
  add_library(${target} SHARED ${ARGN})
  ck2se_target_defaults(${target})
  target_include_directories(${target} PRIVATE
    ${CK2SE_INCLUDE_DIR}
    ${CK2SE_THIRD_PARTY_DIR}
  )
  set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${out_dir}")
endfunction()

ck2se_add_plugin(wasd_pan "${CK2SE_PLUGIN_OUT_DIR}" "${CK2SE_EXAMPLES_DIR}/wasd_pan/wasd_pan.cpp" "${CK2SE_GENERATED_DIR}/version-wasd_pan.rc")

add_subdirectory(test)
