# The unit tests of the service. They are GoogleTest programs; CTest runs
# every test case in them as a test of its own.

include(GoogleTest)

add_executable(ev_charging_tests
    admin_token_test.cpp
    command_line_test.cpp
    command_test.cpp
    console_test.cpp
    environment_test.cpp
    folder_files_test.cpp
    json_rpc_test.cpp
    held_station_runtime.h
    language_settings_test.cpp
    languages_route_test.cpp
    locales_test.cpp
    log_test.cpp
    mcp_control_tools_test.cpp
    mcp_read_tools_test.cpp
    mcp_tools_test.cpp
    mcp_transport_test.cpp
    paths_test.cpp
    periodic_task_test.cpp
    router_test.cpp
    running_server.h
    service_test.cpp
    start_station_route_test.cpp
    start_station_test.cpp
    settings_test.cpp
    station_connection_test.cpp
    station_event_log_test.cpp
    station_events_route_test.cpp
    station_list_test.cpp
    station_location_test.cpp
    station_messages_test.cpp
    station_profile_test.cpp
    station_profiles_test.cpp
    station_service_test.cpp
    station_state_test.cpp
    static_files_test.cpp
    stop_signal_test.cpp
    stop_station_route_test.cpp
    stop_station_test.cpp
    text_test.cpp
    utf8_text_test.cpp
    version_test.cpp)
# The tests of the server send real requests with the client of the HTTP
# library, and read the bodies with the JSON library, so they link both
# libraries themselves.
target_link_libraries(ev_charging_tests
    PRIVATE composition third_party::httplib third_party::json third_party::gtest ev_charging_warnings)

# The version written in project() of the root CMakeLists.txt, given to the
# test apart from the code, so the test sees whether the service reports
# the same number.
target_compile_definitions(ev_charging_tests
    PRIVATE EVC_EXPECTED_VERSION="${PROJECT_VERSION}")

# The folder of the built-in station profiles of the repository, which the
# test of the profiles reads as they are.
target_compile_definitions(ev_charging_tests
    PRIVATE EVC_BUILT_IN_PROFILES="${PROJECT_SOURCE_DIR}/station/profiles")

# The folder of the descriptions of the MCP tools of the repository, which
# the tests of the tools read as they are.
target_compile_definitions(ev_charging_tests
    PRIVATE EVC_REPOSITORY_MCP_TOOLS="${PROJECT_SOURCE_DIR}/mcp")

# The body of POST /v1/stations that the documents send with curl: a
# station in Kyiv with an address in Ukrainian and an emoji. The test of
# the route sends the same file, so the file stays a body the service takes.
target_compile_definitions(ev_charging_tests
    PRIVATE EVC_START_STATION_BODY="${CMAKE_CURRENT_SOURCE_DIR}/data/start_station_kyiv.json")

# The test of the command function runs cmake, the one program every
# build has, and on Windows splits a command line with CommandLineToArgvW
# of shell32.lib, a library of the system itself.
target_compile_definitions(ev_charging_tests
    PRIVATE EVC_CMAKE_PROGRAM="${CMAKE_COMMAND}")
target_link_libraries(ev_charging_tests
    PRIVATE "$<$<PLATFORM_ID:Windows>:shell32>")

# windows.h, which the test of the console includes, without the macros
# min and max and without the rarely used parts of the Windows API.
target_compile_definitions(ev_charging_tests
    PRIVATE "$<$<PLATFORM_ID:Windows>:NOMINMAX;WIN32_LEAN_AND_MEAN>")

gtest_discover_tests(ev_charging_tests)

# The tests of the OCPP library, in a program of their own. Their names in
# CTest start with "ocpp.", so ctest -R ocpp runs them all, and only them.
add_executable(ocpp_tests
    ocpp/frame_test.cpp
    ocpp/messages_1_6_test.cpp
    ocpp/protocol_1_6_test.cpp
    ocpp/test_data.cpp
    ocpp/test_data.h
    ocpp/utc_time_test.cpp)
# infrastructure gives the tests the helper that opens a file by its path
# in UTF-8; the library itself does not use it.
target_link_libraries(ocpp_tests
    PRIVATE ocpp infrastructure third_party::gtest ev_charging_warnings)

# The frames of the test data, valid and invalid, one on each line.
target_compile_definitions(ocpp_tests
    PRIVATE EVC_OCPP_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data/ocpp/1.6")
gtest_discover_tests(ocpp_tests TEST_PREFIX "ocpp.")

# The tests of the station program ev-charging-station, in a program of their
# own: its settings, through station_core, the library of the station
# without its main, and the program itself started as a process against a
# real server of the service, by the test or by the station runtime of
# Windows, so they link composition too. Their names in
# CTest start with "station.", so ctest -R station runs them all.
add_executable(station_tests
    process_station_runtime_test.cpp
    station_process.cpp
    station_process.h
    station_program_test.cpp
    station_settings_test.cpp)
target_link_libraries(station_tests
    PRIVATE station_core composition third_party::httplib third_party::json third_party::gtest
        ev_charging_warnings)

# The test starts the program, so the program is built first; its path
# depends on the generator (Release/ in it with Visual Studio). The
# station gets the built-in profile ac-22-type2 of the repository.
add_dependencies(station_tests ev-charging-station)
target_compile_definitions(station_tests
    PRIVATE
        EVC_STATION_PROGRAM="$<TARGET_FILE:ev-charging-station>"
        EVC_BUILT_IN_PROFILES="${PROJECT_SOURCE_DIR}/station/profiles"
        "$<$<PLATFORM_ID:Windows>:NOMINMAX;WIN32_LEAN_AND_MEAN>")
gtest_discover_tests(station_tests TEST_PREFIX "station.")

# The tests of the container runtime, in a program of their own, against
# fake-container-command, a small program that writes down how it was
# called instead of starting a container, so they run without podman or
# docker. Their names in CTest start with "container.", so
# ctest -R container runs them all, and only them.
add_executable(fake-container-command fake_container_command.cpp)
target_link_libraries(fake-container-command PRIVATE infrastructure text ev_charging_warnings)

add_executable(container_tests container_station_runtime_test.cpp)
target_link_libraries(container_tests PRIVATE infrastructure third_party::gtest ev_charging_warnings)
add_dependencies(container_tests fake-container-command)
target_compile_definitions(container_tests
    PRIVATE
        EVC_FAKE_CONTAINER_COMMAND="$<TARGET_FILE:fake-container-command>"
        EVC_BUILT_IN_PROFILES="${PROJECT_SOURCE_DIR}/station/profiles")
gtest_discover_tests(container_tests TEST_PREFIX "container.")

# The program itself: --version writes the first line of the log, with the
# time, the version and the folder of the program, and then prints the name
# and the version of the project, and nothing else. The dots of the version
# are escaped, so the pattern matches them literally.
string(REPLACE "." "\\." evc_version_pattern "${PROJECT_VERSION}")
set(evc_log_time_pattern "[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]T[0-9][0-9]:[0-9][0-9]:[0-9][0-9]Z")
set(evc_start_line_pattern "${evc_log_time_pattern} INFO ev-charging-service ${evc_version_pattern} runs from [^\r\n]+")
add_test(NAME ServiceProgram.PrintsTheVersionOfTheProject
    COMMAND ev-charging-service --version)
set_tests_properties(ServiceProgram.PrintsTheVersionOfTheProject
    PROPERTIES PASS_REGULAR_EXPRESSION
        "^${evc_start_line_pattern}\r?\nev-charging-service ${evc_version_pattern}\r?\n$")

# The exit codes and the messages of the program, which scripts rely on.
# Each test runs the program through run_program.cmake, which checks the
# exit code and the output together.
#
#   evc_add_program_test(<name> <exit code> <output pattern> <arguments> [<variable>=<value>])
#
# The arguments are separated by "|"; the optional last value holds the
# environment variables for the program, separated by ";". The settings
# need the administrator token, so a test that gets past the settings sets
# EVC_ADMIN_TOKEN.
function(evc_add_program_test name expected_exit_code expected_output arguments)
    add_test(NAME ServiceProgram.${name}
        COMMAND "${CMAKE_COMMAND}"
            "-DPROGRAM=$<TARGET_FILE:ev-charging-service>"
            "-DARGUMENTS=${arguments}"
            "-DEXPECTED_EXIT_CODE=${expected_exit_code}"
            "-DEXPECTED_OUTPUT=${expected_output}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/run_program.cmake")
    if(ARGC GREATER 4)
        set_tests_properties(ServiceProgram.${name} PROPERTIES ENVIRONMENT "${ARGV4}")
    endif()
endfunction()

# On Windows the stations run as processes by default, so every test that
# gets past the settings gives the path of the station program too; on
# other systems the variable is not read.
set(evc_station_program_variable "EVC_STATION_EXECUTABLE=$<TARGET_FILE:ev-charging-station>")
evc_add_program_test(CheckConfigPrintsTheSettings 0
    "EVC_PORT=8080.+EVC_ADMIN_TOKEN=<hidden>.+EVC_MAX_STATIONS=20 \\(default\\).+EVC_STATION_RUNTIME=.+station profiles in .+: ac-7-type2, ac-22-type2, dc-50-multi, dc-150-ccs2, dc-350-hpc.+MCP tools in .+: get_station, list_station_profiles, list_stations, start_station, stop_station"
    "--check-config"
    "EVC_PORT=8080;EVC_ADMIN_TOKEN=test-admin-token;${evc_station_program_variable}")  # evc: not a secret
evc_add_program_test(CheckConfigRefusesAnUnknownStationRuntime 2
    "ERROR EVC_STATION_RUNTIME: \"proces\" is not a station runtime \\(process, container\\)" "--check-config"
    "EVC_ADMIN_TOKEN=test-admin-token;EVC_STATION_RUNTIME=proces")  # evc: not a secret
evc_add_program_test(CheckConfigPrintsTheContainerSettings 0
    "EVC_STATION_RUNTIME=container.+EVC_CONTAINER_COMMAND=sudo -n podman.+EVC_STATION_IMAGE=ev-charging-station:dev \\(default\\)"
    "--check-config"
    "EVC_ADMIN_TOKEN=test-admin-token;EVC_STATION_RUNTIME=container;EVC_CONTAINER_COMMAND=sudo -n podman")  # evc: not a secret
evc_add_program_test(CheckConfigRefusesAnImageThatCouldBeAnOption 2
    "ERROR EVC_STATION_IMAGE: \"--privileged\" is not an image name" "--check-config"
    "EVC_ADMIN_TOKEN=test-admin-token;EVC_STATION_RUNTIME=container;EVC_STATION_IMAGE=--privileged")  # evc: not a secret
if(WIN32)
    evc_add_program_test(CheckConfigRefusesAStationProgramThatIsNotThere 2
        "ERROR EVC_STATION_EXECUTABLE: \"[^\"]+missing.exe\" is not a file" "--check-config"
        "EVC_ADMIN_TOKEN=test-admin-token;EVC_STATION_EXECUTABLE=${CMAKE_CURRENT_BINARY_DIR}/missing.exe")  # evc: not a secret
endif()
# An empty value removes the variable on Windows and is an empty value on
# Linux; both are refused, so the pattern takes either message.
evc_add_program_test(CheckConfigRefusesAMissingAdministratorToken 2
    "ERROR EVC_ADMIN_TOKEN.+the service needs the administrator token" "--check-config" "EVC_ADMIN_TOKEN=")
evc_add_program_test(CheckConfigRefusesNoStations 2
    "ERROR EVC_MAX_STATIONS: \"0\" is not a number of stations \\(1-1000\\)" "--check-config"
    "EVC_ADMIN_TOKEN=test-admin-token;EVC_MAX_STATIONS=0")  # evc: not a secret
evc_add_program_test(CheckConfigRefusesAPortAbove65535 2
    "ERROR EVC_PORT: \"80800\" is not a port \\(1-65535\\)" "--check-config" "EVC_PORT=80800")
evc_add_program_test(CheckConfigRefusesAPortThatIsNotANumber 2
    "ERROR EVC_PORT: \"abc\" is not a port \\(1-65535\\)" "--check-config" "EVC_PORT=abc")
evc_add_program_test(RefusesAnUnknownArgumentWithAHint 2
    "ERROR unknown argument \"--unknown\"; run ev-charging-service --help to see the arguments" "--unknown")
evc_add_program_test(RefusesTwoArgumentsAtOnce 2
    "ERROR the program takes one argument at a time" "--check-config|--version")
evc_add_program_test(HelpNamesTheArguments 0
    "Usage: ev-charging-service \\[--check-config \\| --version \\| --help\\]" "--help")

# A broken station profile stops the program with code 2 and a message
# that names the file and the field. The test runs a copy of the program
# in a folder of its own in the build folder, with only the broken
# profile of tests/data next to it; the fixture makes the copy first.
set(evc_broken_profile_folder "${CMAKE_CURRENT_BINARY_DIR}/broken-profile")
add_test(NAME ServiceProgram.CopyTheProgramWithABrokenProfile
    COMMAND "${CMAKE_COMMAND}"
        "-DPROGRAM=$<TARGET_FILE:ev-charging-service>"
        "-DFOLDER=${evc_broken_profile_folder}"
        "-DPROFILE=${CMAKE_CURRENT_SOURCE_DIR}/data/broken-profile/ac-7-type2.json"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/copy_program_with_profile.cmake")
set_tests_properties(ServiceProgram.CopyTheProgramWithABrokenProfile
    PROPERTIES FIXTURES_SETUP evc_broken_profile)
add_test(NAME ServiceProgram.CheckConfigRefusesABrokenProfile
    COMMAND "${CMAKE_COMMAND}"
        "-DPROGRAM=${evc_broken_profile_folder}/$<TARGET_FILE_NAME:ev-charging-service>"
        "-DARGUMENTS=--check-config"
        "-DEXPECTED_EXIT_CODE=2"
        "-DEXPECTED_OUTPUT=ERROR station profile .+ac-7-type2.json: connectors.0..max_power_kw: 0 is not above zero"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/run_program.cmake")
set_tests_properties(ServiceProgram.CheckConfigRefusesABrokenProfile
    PROPERTIES FIXTURES_REQUIRED evc_broken_profile
        ENVIRONMENT "EVC_ADMIN_TOKEN=test-admin-token;${evc_station_program_variable}")  # evc: not a secret

# A broken description of an MCP tool stops the program with code 2 too,
# with a message that names the file and the field. The copy of the
# program has one good profile of the repository and the broken tool of
# tests/data next to it.
set(evc_broken_mcp_tool_folder "${CMAKE_CURRENT_BINARY_DIR}/broken-mcp-tool")
add_test(NAME ServiceProgram.CopyTheProgramWithABrokenMcpTool
    COMMAND "${CMAKE_COMMAND}"
        "-DPROGRAM=$<TARGET_FILE:ev-charging-service>"
        "-DFOLDER=${evc_broken_mcp_tool_folder}"
        "-DPROFILE=${PROJECT_SOURCE_DIR}/station/profiles/ac-22-type2.json"
        "-DMCP_TOOL=${CMAKE_CURRENT_SOURCE_DIR}/data/broken-mcp-tool/get_station.json"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/copy_program_with_profile.cmake")
set_tests_properties(ServiceProgram.CopyTheProgramWithABrokenMcpTool
    PROPERTIES FIXTURES_SETUP evc_broken_mcp_tool)
add_test(NAME ServiceProgram.CheckConfigRefusesABrokenMcpTool
    COMMAND "${CMAKE_COMMAND}"
        "-DPROGRAM=${evc_broken_mcp_tool_folder}/$<TARGET_FILE_NAME:ev-charging-service>"
        "-DARGUMENTS=--check-config"
        "-DEXPECTED_EXIT_CODE=2"
        "-DEXPECTED_OUTPUT=ERROR MCP tool .+get_station.json: inputSchema.properties.id.pattern: is required for a part of route.path"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/run_program.cmake")
set_tests_properties(ServiceProgram.CheckConfigRefusesABrokenMcpTool
    PROPERTIES FIXTURES_REQUIRED evc_broken_mcp_tool
        ENVIRONMENT "EVC_ADMIN_TOKEN=test-admin-token;${evc_station_program_variable}")  # evc: not a secret

# The command line of the station program: --version prints the name and
# the version of the project and nothing else (after the version only the
# end of the line, so the pattern stays one line on the command line of
# CMake), and a missing EVC_STATION_ID
# stops it with code 2 and a message that names the variable. An empty
# value removes the variable on Windows and is an empty value on Linux;
# both are refused, so the pattern takes either message.
add_test(NAME station.Program.PrintsTheVersionOfTheProject
    COMMAND "${CMAKE_COMMAND}"
        "-DPROGRAM=$<TARGET_FILE:ev-charging-station>"
        "-DARGUMENTS=--version"
        "-DEXPECTED_EXIT_CODE=0"
        "-DEXPECTED_OUTPUT=^ev-charging-station ${evc_version_pattern}[^.0-9]*$"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/run_program.cmake")
add_test(NAME station.Program.RefusesAMissingStationId
    COMMAND "${CMAKE_COMMAND}"
        "-DPROGRAM=$<TARGET_FILE:ev-charging-station>"
        "-DARGUMENTS="
        "-DEXPECTED_EXIT_CODE=2"
        "-DEXPECTED_OUTPUT=ERROR EVC_STATION_ID( is not set|: the value is empty); the station needs the id the service gave it"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/run_program.cmake")
set_tests_properties(station.Program.RefusesAMissingStationId PROPERTIES ENVIRONMENT "EVC_STATION_ID=")

# The folder of the Visual Studio solution: the test programs and the fake
# container command they use.
set_target_properties(ev_charging_tests ocpp_tests station_tests container_tests fake-container-command
    PROPERTIES FOLDER "Tests")
