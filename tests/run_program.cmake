# Runs a program once and checks its exit code and its output, for the
# tests of the command line that scripts rely on. CTest alone cannot check
# both: a test with PASS_REGULAR_EXPRESSION ignores the exit code.
#
#   cmake -D PROGRAM=<file> -D ARGUMENTS=<arguments, separated by "|">
#         -D EXPECTED_EXIT_CODE=<number> -D EXPECTED_OUTPUT=<regular expression>
#         -P run_program.cmake
#
# The output checked is the standard output and the standard error
# together. The program inherits the environment of this script, so the
# ENVIRONMENT property of the test sets its environment variables.

foreach(required PROGRAM EXPECTED_EXIT_CODE EXPECTED_OUTPUT)
    if(NOT DEFINED ${required})
        message(FATAL_ERROR "run_program.cmake needs -D ${required}=...")
    endif()
endforeach()

# The arguments come separated by "|", because a ";" would split the -D
# option on the command line of CTest.
set(arguments "")
if(DEFINED ARGUMENTS AND NOT ARGUMENTS STREQUAL "")
    string(REPLACE "|" ";" arguments "${ARGUMENTS}")
endif()

execute_process(
    COMMAND "${PROGRAM}" ${arguments}
    RESULT_VARIABLE exit_code
    OUTPUT_VARIABLE output
    ERROR_VARIABLE output)

if(NOT exit_code STREQUAL EXPECTED_EXIT_CODE)
    message(FATAL_ERROR "exit code ${exit_code}, expected ${EXPECTED_EXIT_CODE}; the output:\n${output}")
endif()

if(NOT output MATCHES "${EXPECTED_OUTPUT}")
    message(FATAL_ERROR "the output does not match \"${EXPECTED_OUTPUT}\":\n${output}")
endif()

message(STATUS "exit code ${exit_code} and the output as expected")
