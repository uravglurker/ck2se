set(CK2SE_FIXTURE_PLUGIN_DIR "${CK2SE_TEST_OUT_DIR}/plugins")
set(CK2SE_FIXTURE_ABI_DIR "${CK2SE_TEST_OUT_DIR}/abi")
set(CK2SE_FIXTURE_HOOKFAIL_DIR "${CK2SE_TEST_OUT_DIR}/hookfail")
set(CK2SE_CK2NET_TEST_DIR "${CK2SE_TEST_OUT_DIR}/ck2net")

function(ck2se_test_exe target)
  add_executable(${target} ${ARGN})
  set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CK2SE_TEST_OUT_DIR}")
endfunction()

function(ck2se_add_test name target)
  add_test(NAME ${name} COMMAND $<TARGET_FILE:${target}> ${ARGN})
  set_tests_properties(${name} PROPERTIES WORKING_DIRECTORY "${CMAKE_BINARY_DIR}")
endfunction()

# --- logic tests -------------------------------------------------------------

ck2se_test_exe(config_test config_test.cpp "${CK2SE_CORE_DIR}/config.cpp")
ck2se_target_defaults(config_test)
target_include_directories(config_test PRIVATE
  ${CK2SE_INCLUDE_DIR} ${CK2SE_CORE_DIR} ${CK2SE_THIRD_PARTY_DIR})
target_compile_options(config_test PRIVATE /WX /Od)
ck2se_add_test(config_test config_test)

ck2se_test_exe(wasd_pan_test wasd_pan_test.cpp)
ck2se_target_defaults(wasd_pan_test)
target_include_directories(wasd_pan_test PRIVATE ${CK2SE_EXAMPLES_DIR}/wasd_pan)
target_compile_options(wasd_pan_test PRIVATE /permissive- /WX /Od)
ck2se_add_test(wasd_pan_test wasd_pan_test)

# --- public headers: each header compiles standalone with /W4 /permissive- /WX ---

file(GLOB CK2SE_PUBLIC_HEADERS "${CK2SE_INCLUDE_DIR}/*.h")
set(CK2SE_HEADER_TU_DIR "${CMAKE_BINARY_DIR}/generated/public_headers")
file(MAKE_DIRECTORY "${CK2SE_HEADER_TU_DIR}")
set(CK2SE_HEADER_TUS "")
foreach(_header IN LISTS CK2SE_PUBLIC_HEADERS)
  get_filename_component(_stem "${_header}" NAME_WE)
  set(_tu "${CK2SE_HEADER_TU_DIR}/${_stem}.cpp")
  file(WRITE "${_tu}" "#include \"${_header}\"\n")
  list(APPEND CK2SE_HEADER_TUS "${_tu}")
endforeach()
add_library(ck2se_headers_standalone OBJECT ${CK2SE_HEADER_TUS})
ck2se_target_defaults(ck2se_headers_standalone)
target_include_directories(ck2se_headers_standalone PRIVATE ${CK2SE_INCLUDE_DIR})
target_compile_options(ck2se_headers_standalone PRIVATE /permissive- /WX)

ck2se_test_exe(headers_test headers_test.cpp)
ck2se_target_defaults(headers_test)
target_include_directories(headers_test PRIVATE ${CK2SE_INCLUDE_DIR})
target_compile_options(headers_test PRIVATE /permissive- /WX /Od)
# The public ABI asserts the release MSVC std::string layout.
ck2se_add_test(headers_test headers_test)

# --- hook engine -------------------------------------------------------------

set(CK2SE_HOOK_CORE_SOURCES
  "${CK2SE_CORE_DIR}/hook_decode.cpp"
  "${CK2SE_CORE_DIR}/hook.cpp"
  "${CK2SE_CORE_DIR}/hook_pool.cpp"
  "${CK2SE_CORE_DIR}/hook_guard.cpp"
)

ck2se_test_exe(hook_test
  hook_test.cpp
  hook_test_fault.cpp
  hook_test_concurrency.cpp
  ${CK2SE_HOOK_CORE_SOURCES}
)
ck2se_target_defaults(hook_test)
target_include_directories(hook_test PRIVATE
  ${CK2SE_INCLUDE_DIR} ${CK2SE_CORE_DIR} ${CK2SE_THIRD_PARTY_DIR})
target_compile_options(hook_test PRIVATE /permissive- /WX /Od)
ck2se_add_test(hook_test hook_test)

ck2se_test_exe(hook_bench
  hook_test.cpp
  hook_test_fault.cpp
  hook_test_concurrency.cpp
  ${CK2SE_HOOK_CORE_SOURCES}
)
ck2se_target_defaults(hook_bench)
target_include_directories(hook_bench PRIVATE
  ${CK2SE_INCLUDE_DIR} ${CK2SE_CORE_DIR} ${CK2SE_THIRD_PARTY_DIR})
target_compile_options(hook_bench PRIVATE /permissive- /WX)
ck2se_add_test(hook_bench hook_bench)

ck2se_test_exe(save_hook_test
  save_hook_test.cpp
  ${CK2SE_HOOK_CORE_SOURCES}
  "${CK2SE_CORE_DIR}/save_hook.cpp"
  "${CK2SE_CORE_DIR}/log.cpp"
  "${CK2SE_CORE_DIR}/host_image.cpp"
)
ck2se_target_defaults(save_hook_test)
target_include_directories(save_hook_test PRIVATE
  ${CK2SE_INCLUDE_DIR} ${CK2SE_CORE_DIR} ${CK2SE_THIRD_PARTY_DIR})
target_compile_options(save_hook_test PRIVATE /permissive- /Od)
# log.cpp and host_image.cpp link for LogWrite; the warnings-as-errors gate stays
# on the hook and save-hook modules.
set_source_files_properties(
  ${CK2SE_HOOK_CORE_SOURCES}
  "${CK2SE_CORE_DIR}/save_hook.cpp"
  PROPERTIES COMPILE_OPTIONS "/WX"
)
target_link_libraries(save_hook_test PRIVATE bcrypt)
ck2se_add_test(save_hook_test save_hook_test)

# --- launcher and init signal ------------------------------------------------

ck2se_test_exe(init_signal_test init_signal_test.cpp "${CK2SE_CORE_DIR}/init_signal.cpp")
ck2se_target_defaults(init_signal_test)
target_include_directories(init_signal_test PRIVATE ${CK2SE_CORE_DIR})
target_compile_options(init_signal_test PRIVATE /permissive- /WX /Od)
ck2se_add_test(init_signal_test init_signal_test)

ck2se_test_exe(launcher_guard_test launcher_guard_test.cpp "${CK2SE_CORE_DIR}/init_signal.cpp")
ck2se_target_defaults(launcher_guard_test)
target_compile_definitions(launcher_guard_test PRIVATE "CK2SE_VERSION_WSTR=L\"${CK2SE_VERSION}\"")
target_include_directories(launcher_guard_test PRIVATE
  ${CK2SE_INCLUDE_DIR} ${CK2SE_CORE_DIR} ${CK2SE_THIRD_PARTY_DIR})
target_link_libraries(launcher_guard_test PRIVATE user32 shell32 comdlg32 advapi32 urlmon)
ck2se_add_test(launcher_guard_test launcher_guard_test)

ck2se_test_exe(launcher_discovery_test launcher_discovery_test.cpp)
ck2se_target_defaults(launcher_discovery_test)
target_compile_options(launcher_discovery_test PRIVATE /permissive- /WX /Od)
ck2se_add_test(launcher_discovery_test launcher_discovery_test)

ck2se_test_exe(log_presentation_test log_presentation_test.cpp)
ck2se_target_defaults(log_presentation_test)
target_compile_options(log_presentation_test PRIVATE /permissive- /WX /Od)
ck2se_add_test(log_presentation_test log_presentation_test)

ck2se_test_exe(user_directory_test
  user_directory_test.cpp
  "${CK2SE_CORE_DIR}/user_directory.cpp"
  "${CK2SE_CORE_DIR}/log.cpp"
  "${CK2SE_CORE_DIR}/host_image.cpp"
)
ck2se_target_defaults(user_directory_test)
target_include_directories(user_directory_test PRIVATE
  ${CK2SE_INCLUDE_DIR} ${CK2SE_CORE_DIR} ${CK2SE_THIRD_PARTY_DIR})
target_link_libraries(user_directory_test PRIVATE bcrypt shell32)
ck2se_add_test(user_directory_test user_directory_test)

ck2se_test_exe(init_instance_test
  init_instance_test.cpp
  "${CK2SE_CORE_DIR}/init.cpp"
  "${CK2SE_CORE_DIR}/init_signal.cpp"
  "${CK2SE_CORE_DIR}/al_probe.cpp"
)
ck2se_target_defaults(init_instance_test)
target_compile_definitions(init_instance_test PRIVATE CK2SE_TEST_INSTANCE_GUARD "CK2SE_VERSION_STR=\"${CK2SE_VERSION}\"")
target_link_libraries(init_instance_test PRIVATE ck2se_core_base bcrypt shell32)
ck2se_add_test(init_instance_test init_instance_test)

add_test(NAME init_instance_variants
  COMMAND ${CMAKE_COMMAND}
    "-DTEST_EXE=$<TARGET_FILE:init_instance_test>"
    "-DTEST_DIR=$<TARGET_FILE_DIR:init_instance_test>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/run_init_instance_variants.cmake"
)
set_tests_properties(init_instance_variants PROPERTIES WORKING_DIRECTORY "${CMAKE_BINARY_DIR}")

ck2se_test_exe(ck2se_launcher_test
  "${CK2SE_DIR}/loader/main.cpp"
  "${CK2SE_CORE_DIR}/init_signal.cpp"
)
set_target_properties(ck2se_launcher_test PROPERTIES OUTPUT_NAME "ck2se-launcher-test")
ck2se_target_defaults(ck2se_launcher_test)
target_compile_definitions(ck2se_launcher_test PRIVATE "CK2SE_VERSION_WSTR=L\"${CK2SE_VERSION}\"")
target_include_directories(ck2se_launcher_test PRIVATE
  ${CK2SE_INCLUDE_DIR} ${CK2SE_CORE_DIR} ${CK2SE_THIRD_PARTY_DIR})
target_link_options(ck2se_launcher_test PRIVATE /ENTRY:wWinMainCRTStartup)
target_link_libraries(ck2se_launcher_test PRIVATE user32 shell32 comdlg32 advapi32 urlmon)

ck2se_test_exe(sleeper sleeper.cpp)
ck2se_target_defaults(sleeper)

# --- plugin fixtures ---------------------------------------------------------

function(ck2se_fixture_plugin target out_dir source)
  add_library(${target} SHARED "${source}")
  ck2se_target_defaults(${target})
  target_include_directories(${target} PRIVATE ${CK2SE_INCLUDE_DIR} ${CK2SE_THIRD_PARTY_DIR})
  set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${out_dir}")
endfunction()

set(CK2SE_BROKEN_NAMES
  broken-missingload
  broken-missingversion
  broken-badbuild
  broken-loadfalse
  broken-throw
  broken-crash
  broken-newextender
  broken-newdataversion
  broken-nobuilds
)
set(CK2SE_BROKEN_MODES 1 2 3 4 5 6 7 8 9)
foreach(_name _mode IN ZIP_LISTS CK2SE_BROKEN_NAMES CK2SE_BROKEN_MODES)
  ck2se_fixture_plugin(${_name} "${CK2SE_FIXTURE_PLUGIN_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/plugins/broken_plugin.cpp")
  target_compile_definitions(${_name} PRIVATE BROKEN_MODE=${_mode})
endforeach()

ck2se_fixture_plugin(zabi_fixture "${CK2SE_FIXTURE_PLUGIN_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/plugins/abi_fixture.cpp")
set(CK2SE_FIXTURE_MOD_PLUGIN_DIR "${CK2SE_TEST_OUT_DIR}/modplugins")
ck2se_fixture_plugin(zmod_fixture "${CK2SE_FIXTURE_MOD_PLUGIN_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/plugins/abi_fixture.cpp")
target_compile_definitions(zmod_fixture PRIVATE "CK2SE_FIXTURE_PLUGIN_NAME=\"ModFixture\"")
ck2se_fixture_plugin(zhook "${CK2SE_FIXTURE_PLUGIN_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/plugins/hook_plugin.cpp")
ck2se_fixture_plugin(zconfig "${CK2SE_FIXTURE_PLUGIN_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/plugins/config_plugin.cpp")

set(CK2SE_SHARE_NAMES zshare-a zshare-b zshare-cfail)
set(CK2SE_SHARE_ROLES 1 2 3)
foreach(_name _role IN ZIP_LISTS CK2SE_SHARE_NAMES CK2SE_SHARE_ROLES)
  ck2se_fixture_plugin(${_name} "${CK2SE_FIXTURE_PLUGIN_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/plugins/share_plugin.cpp")
  target_compile_definitions(${_name} PRIVATE SHARE_ROLE=${_role})
endforeach()

ck2se_fixture_plugin(BrokenFunctionVersion "${CK2SE_FIXTURE_ABI_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/plugins/broken_plugin.cpp")
target_compile_definitions(BrokenFunctionVersion PRIVATE BROKEN_MODE=11)

ck2se_fixture_plugin(broken-hookthenfail "${CK2SE_FIXTURE_HOOKFAIL_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/plugins/broken_plugin.cpp")
target_compile_definitions(broken-hookthenfail PRIVATE BROKEN_MODE=10)

# --- plugin ABI and mod-plugin harnesses -------------------------------------

ck2se_test_exe(plugin_abi_test plugin_abi_test.cpp)
ck2se_target_defaults(plugin_abi_test)
target_link_libraries(plugin_abi_test PRIVATE ck2se_core_base bcrypt shell32)

ck2se_test_exe(mod_plugins_test mod_plugins_test.cpp)
ck2se_target_defaults(mod_plugins_test)
target_link_libraries(mod_plugins_test PRIVATE ck2se_core_base bcrypt shell32)

ck2se_test_exe(bundled_mods_test bundled_mods_test.cpp)
ck2se_target_defaults(bundled_mods_test)
target_link_libraries(bundled_mods_test PRIVATE ck2se_core_base bcrypt shell32)
ck2se_add_test(bundled_mods_test bundled_mods_test)

add_test(NAME plugin_fixtures_setup
  COMMAND "${CK2SE_CLI_EXE}" plugin-fixtures
    --test-dir "$<TARGET_FILE_DIR:plugin_abi_test>")
set_tests_properties(plugin_fixtures_setup PROPERTIES
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
  FIXTURES_SETUP plugin_modtest)

ck2se_add_test(plugin_abi_test plugin_abi_test)
set_tests_properties(plugin_abi_test PROPERTIES FIXTURES_REQUIRED plugin_modtest)

ck2se_add_test(mod_plugins_test mod_plugins_test)
ck2se_add_test(mod_plugins_duplicate_core mod_plugins_test --duplicate-core)
ck2se_add_test(mod_plugins_two_phase mod_plugins_test --two-phase)
ck2se_add_test(mod_plugins_enabled mod_plugins_test --enabled)
ck2se_add_test(mod_plugins_re_exec mod_plugins_test --re-exec)
ck2se_add_test(mod_plugins_missing mod_plugins_test --missing)
ck2se_add_test(mod_plugins_missing_dir mod_plugins_test --missing-dir)
ck2se_add_test(mod_plugins_settings_list mod_plugins_test --settings list)
ck2se_add_test(mod_plugins_settings_empty mod_plugins_test --settings empty)
ck2se_add_test(mod_plugins_settings_nokey mod_plugins_test --settings nokey)
ck2se_add_test(mod_plugins_settings_malformed mod_plugins_test --settings malformed)
ck2se_add_test(mod_plugins_settings_huge mod_plugins_test --settings huge)
ck2se_add_test(mod_plugins_settings_missing mod_plugins_test --settings missing)
ck2se_add_test(mod_plugins_settings_locked mod_plugins_test --settings locked)
ck2se_add_test(mod_plugins_settings_precedence mod_plugins_test --settings precedence)
ck2se_add_test(mod_plugins_settings_shapes mod_plugins_test --settings shapes)
set_tests_properties(
  mod_plugins_test mod_plugins_two_phase mod_plugins_enabled mod_plugins_re_exec
  mod_plugins_missing mod_plugins_missing_dir
  mod_plugins_settings_list mod_plugins_settings_empty mod_plugins_settings_nokey
  mod_plugins_settings_malformed mod_plugins_settings_huge
  mod_plugins_settings_missing mod_plugins_settings_locked
  mod_plugins_settings_precedence mod_plugins_settings_shapes
  PROPERTIES FIXTURES_REQUIRED plugin_modtest)

# Launcher process checks: argument pass-through to the game and the refusal
# to start beside a running game. Both use copies of test binaries under the
# test output directory; the real game executable is never touched.
add_test(NAME launcher_passthrough_process
  COMMAND "${CK2SE_CLI_EXE}" launcher-process-test
    --test-dir "$<TARGET_FILE_DIR:ck2se_launcher_test>"
    --mode passthrough)
add_test(NAME launcher_live_game_refusal
  COMMAND "${CK2SE_CLI_EXE}" launcher-process-test
    --test-dir "$<TARGET_FILE_DIR:ck2se_launcher_test>"
    --mode refusal)
set_tests_properties(launcher_passthrough_process launcher_live_game_refusal PROPERTIES
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
  RUN_SERIAL TRUE)

# --- ck2net native plugin harness --------------------------------------------

ck2se_test_exe(registry_gate_test registry_gate_test.cpp "${CK2SE_CORE_DIR}/registry_gate.cpp")
ck2se_target_defaults(registry_gate_test)
target_include_directories(registry_gate_test PRIVATE ${CK2SE_CORE_DIR})
target_compile_options(registry_gate_test PRIVATE /permissive- /Od)
ck2se_add_test(registry_gate_test registry_gate_test)

if(CK2SE_NETHOST_DIR)
  ck2se_test_exe(ck2net_plugin_test
    ck2net_plugin_test_main.cpp
    ck2net_plugin_test_fixture.cpp
    ck2net_plugin_test_game_thread.cpp
    ck2net_plugin_test_save_bridge.cpp
    ck2net_plugin_test_rules.cpp
    ck2net_plugin_test_detour.cpp
    ck2net_plugin_test_action.cpp
    ck2net_plugin_test_character_fixture.cpp
    ck2net_plugin_test_character.cpp
    ck2net_plugin_test_session.cpp
    ck2net_plugin_test_container.cpp
    ck2net_plugin_test_sets.cpp
    ck2net_plugin_test_standins_clause.cpp
    ck2net_plugin_test_standins_engine.cpp
    ck2net_plugin_test_standins_event.cpp
    ck2net_plugin_test_standins_scope.cpp
    ck2net_plugin_test_title.cpp
    ck2net_plugin_test_character_wiring.cpp
    ck2net_plugin_test_timed_flags.cpp
    ck2net_plugin_test_base_wiring.cpp
    ck2net_plugin_test_plugin_load.cpp
    ck2net_plugin_test_scope_link.cpp
    ck2net_plugin_test_managed_host.cpp
    ck2net_plugin_test_managed_decision.cpp
    ck2net_plugin_test_managed_effect.cpp
    ck2net_plugin_test_managed_event.cpp
    ck2net_plugin_test_console.cpp
    ck2net_plugin_test_tier2.cpp
    ck2net_plugin_test_override.cpp
    ck2net_plugin_test_score_value.cpp
    ck2net_plugin_test_content.cpp
    ck2net_plugin_test_minor_title.cpp
    ck2net_plugin_test_job_title.cpp
    ck2net_plugin_test_job_action.cpp
    ck2net_plugin_test_council_position.cpp
    ck2net_plugin_test_cb_type.cpp
    ck2net_plugin_test_mercenary.cpp
    ck2net_plugin_test_government.cpp
    ck2net_plugin_test_retinue_subunit.cpp
    ck2net_plugin_test_wonder.cpp
    ck2net_plugin_test_trade_offmap.cpp
    ck2net_plugin_test_artifact_bloodline.cpp
    ck2net_plugin_test_artifact_runtime.cpp
    ck2net_plugin_test_objective_execution.cpp
    ck2net_plugin_test_council_voting.cpp
    ck2net_plugin_test_religion_feature.cpp
    ck2net_plugin_test_holding_type.cpp
    ck2net_plugin_test_culture.cpp
    ck2net_plugin_test_religion.cpp
    ck2net_plugin_test_trait.cpp
    ck2net_plugin_test_law.cpp
    ck2net_plugin_test_succession_voting.cpp
    ck2net_plugin_test_opinion_modifier.cpp
    ck2net_plugin_test_religion_modifier.cpp
    ck2net_plugin_test_event_modifier.cpp
    ck2net_plugin_test_modifier_block.cpp
    ck2net_plugin_test_game_rule.cpp
    ck2net_plugin_test_nickname.cpp
    ck2net_plugin_test_sprite.cpp
    ck2net_plugin_test_screenshot.cpp
    ck2net_plugin_test_image.cpp
    ck2net_plugin_test_active_events.cpp
    ck2net_plugin_test_decision_tooltips.cpp
    ck2net_modifier_fixture.cpp
    "${CK2NET_PLUGIN_DIR}/ck2net_decision_tooltips.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_rules.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_character.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_artifact.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_timed_flags.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_title.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_world.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_screenshot.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_screenshot_png.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_image.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_sprite_transform.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_image_gif.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_image_webp.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_webp_vendor_dec.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_webp_vendor_demux.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_webp_vendor_dsp.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_webp_vendor_utils.cpp"
    "${CK2NET_PLUGIN_DIR}/ck2net_active_events.cpp"
    "${CK2NET_NATIVE_DIR}/ck2net_base.cpp"
    "${CK2NET_NATIVE_DIR}/ck2net_base_fixture.cpp"
    "${CK2NET_NATIVE_DIR}/ck2net_content.cpp"
    "${CK2NET_NATIVE_DIR}/ck2net_content_fixture.cpp"
    "${CK2NET_NATIVE_DIR}/ck2net_action.cpp"
    "${CK2NET_NATIVE_DIR}/ck2net_tier2.cpp"
    "${CK2NET_NATIVE_DIR}/ck2net_tier2_internal.cpp"
    "${CK2NET_NATIVE_DIR}/ck2net_tier2_effect.cpp"
    ${CK2SE_HOOK_CORE_SOURCES}
  )
  ck2se_target_defaults(ck2net_plugin_test)
  target_include_directories(ck2net_plugin_test PRIVATE
    ${CK2SE_INCLUDE_DIR}
    ${CK2SE_CORE_DIR}
    ${CK2NET_PLUGIN_DIR}
    ${CK2NET_NATIVE_DIR}
    ${CK2NET_NATIVE_DIR}/gen
    ${CK2SE_THIRD_PARTY_DIR}
  )
  target_compile_options(ck2net_plugin_test PRIVATE /permissive- /Od)
  target_link_libraries(ck2net_plugin_test PRIVATE windowscodecs ole32)

  # The plugin with CK2NET_TEST_SEAMS compiled in: the harness DLL, never shipped.
  add_library(CK2NET_TestSeams SHARED
    ${CK2NET_PLUGIN_SOURCES}
    "${CK2NET_PLUGIN_DIR}/ck2net_test_seam.cpp"
    ${CK2NET_CLAUSE_SOURCES}
    "${CK2SE_CORE_DIR}/registry_gate.cpp"
  )
  ck2se_target_defaults(CK2NET_TestSeams)
  target_compile_definitions(CK2NET_TestSeams PRIVATE CK2NET_TEST_SEAMS CK2NET_PLUGIN_VERSION=${CK2SE_VERSION_PACKED})
  target_include_directories(CK2NET_TestSeams PRIVATE
    ${CK2SE_INCLUDE_DIR}
    ${CK2SE_CORE_DIR}
    ${CK2SE_THIRD_PARTY_DIR}
    ${CK2NET_NATIVE_DIR}
    ${CK2NET_NATIVE_DIR}/gen
    ${CK2SE_NETHOST_DIR}
  )
  # Same DLL name as the shipped CK2NET plugin, so keep its import library and
  # export file out of build/lib or parallel linkers race on ck2net.lib/.exp.
  set_target_properties(CK2NET_TestSeams PROPERTIES
    OUTPUT_NAME ck2net
    RUNTIME_OUTPUT_DIRECTORY "${CK2SE_CK2NET_TEST_DIR}"
    ARCHIVE_OUTPUT_DIRECTORY "${CK2SE_CK2NET_TEST_DIR}"
    IMPORT_LIBRARY_OUTPUT_DIRECTORY "${CK2SE_CK2NET_TEST_DIR}")
  target_link_libraries(CK2NET_TestSeams PRIVATE windowscodecs ole32)
endif()

# Generated tables compile on their own so a drift in the generated headers
# fails the build even when no binary links the translation unit.
add_library(ck2net_content_table_check OBJECT
  "${CK2NET_NATIVE_DIR}/gen/ck2net_content_table.g.cpp")
ck2se_target_defaults(ck2net_content_table_check)
target_include_directories(ck2net_content_table_check PRIVATE
  ${CK2NET_NATIVE_DIR} ${CK2NET_NATIVE_DIR}/gen)

add_library(ck2net_base_table_check OBJECT
  "${CK2NET_NATIVE_DIR}/gen/ck2net_base_table.g.cpp")
ck2se_target_defaults(ck2net_base_table_check)
target_include_directories(ck2net_base_table_check PRIVATE
  ${CK2NET_NATIVE_DIR} ${CK2NET_NATIVE_DIR}/gen)
