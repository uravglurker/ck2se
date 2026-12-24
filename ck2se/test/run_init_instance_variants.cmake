# Runs the two instance-guard variants that need a pre-existing log file:
#   --refused-before-log  a refused Init must leave the live log byte-for-byte intact
#   --live-core           a refused duplicate Init leaves a live core enabled
if(NOT DEFINED TEST_EXE OR NOT DEFINED TEST_DIR)
  message(FATAL_ERROR "TEST_EXE and TEST_DIR are required")
endif()

file(WRITE "${TEST_DIR}/CK2SE.log" "evidence: the live core wrote this line\n")
file(REMOVE "${TEST_DIR}/CK2SE.refused.log")

execute_process(COMMAND "${TEST_EXE}" --refused-before-log RESULT_VARIABLE _code)
if(NOT _code EQUAL 0)
  message(FATAL_ERROR "init_instance_test --refused-before-log failed with exit code ${_code}")
endif()

execute_process(COMMAND "${TEST_EXE}" --live-core RESULT_VARIABLE _code)
if(NOT _code EQUAL 0)
  message(FATAL_ERROR "init_instance_test --live-core failed with exit code ${_code}")
endif()

file(REMOVE "${TEST_DIR}/CK2SE.log" "${TEST_DIR}/CK2SE.refused.log")
