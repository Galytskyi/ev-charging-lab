# The station program ev-charging-station: one simulated charging station. The
# same program runs as a local process on Windows and in a container on
# Linux; the service passes its settings as environment variables.
#
#   main.cpp --> station_core --+--> text    (UTF-8, environment, log)
#                               +--> ocpp    (OCPP frames and messages)
#                               +--> domain  (profiles, version)
#
# The station uses no module of the service besides these: it knows the
# service only through its WebSocket connection. On Windows the program is
# station/Release/ev-charging-station.exe in the build folder, on Linux
# station/ev-charging-station.

# Everything but main, in a library, so the tests can use it too.
add_library(station_core STATIC
    src/profile_text.cpp
    src/profile_text.h
    src/program.cpp
    src/program.h
    src/station_client.cpp
    src/station_client.h
    src/station_settings.cpp
    src/station_settings.h
    src/stop_request.cpp
    src/stop_request.h)
target_include_directories(station_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(station_core
    PUBLIC domain ocpp text
    PRIVATE third_party::httplib third_party::json ev_charging_warnings)

# windows.h without the macros min and max, which break std::min and
# std::max, and without the rarely used parts of the Windows API.
target_compile_definitions(station_core
    PRIVATE "$<$<PLATFORM_ID:Windows>:NOMINMAX;WIN32_LEAN_AND_MEAN>")

# The program. It only hands the command line to station_core and returns
# the exit code.
add_executable(ev-charging-station src/main.cpp)
target_link_libraries(ev-charging-station PRIVATE station_core ev_charging_warnings)

# The folder of the Visual Studio solution.
set_target_properties(station_core ev-charging-station PROPERTIES FOLDER "Station")
