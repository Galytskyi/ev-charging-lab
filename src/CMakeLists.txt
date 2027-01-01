# The service: six modules as static libraries and a thin main.
#
# An arrow means "uses". A module links only the modules its arrows point
# to, so a call the other way does not link:
#
#   main --> composition --+--> http -------------+
#                          +--> infrastructure ---+--> application --> domain
#                                  |                                     ^
#                                  +--> ocpp ----------------------------+
#
# ocpp, the OCPP protocol, stands beside application above domain: only
# the station connections of infrastructure, and composition, use it.
# text, UTF-8 text at the boundaries of the system (the conversion on
# Windows, environment variables, the console, the log), uses no module:
# infrastructure, composition and main use it, and so does the station
# program in station/.
#
# Each module adds the folder src/ to the include path of its users, so the
# code includes a header with its module: "domain/version.h".

add_subdirectory(text)
add_subdirectory(domain)
add_subdirectory(ocpp)
add_subdirectory(application)
add_subdirectory(http)
add_subdirectory(infrastructure)
add_subdirectory(composition)

# The program. It only hands the command line to composition and returns the
# exit code. On Windows it is src/Release/ev-charging-service.exe in the
# build folder, on Linux src/ev-charging-service.
add_executable(ev-charging-service main.cpp)
target_link_libraries(ev-charging-service PRIVATE composition ev_charging_warnings)

# The files of the page, from frontend/, copied to the folder ui next to the
# program, where the service serves them at /ui/. The copy runs at every
# build, so a change of a page file alone reaches the folder too, without a
# change of the program.
add_custom_target(ev-charging-ui ALL
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${PROJECT_SOURCE_DIR}/frontend"
        "$<TARGET_FILE_DIR:ev-charging-service>/ui"
    COMMENT "Copying the page files to the folder ui next to the program"
    VERBATIM)
add_dependencies(ev-charging-service ev-charging-ui)

# The station profiles, from station/profiles/, copied to the folder
# profiles next to the program, where the service reads them at startup.
# Like the page files, they are copied at every build, so a changed profile
# reaches the folder without a change of the program.
add_custom_target(ev-charging-profiles ALL
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${PROJECT_SOURCE_DIR}/station/profiles"
        "$<TARGET_FILE_DIR:ev-charging-service>/profiles"
    COMMENT "Copying the station profiles to the folder profiles next to the program"
    VERBATIM)
add_dependencies(ev-charging-service ev-charging-profiles)

# The descriptions of the MCP tools, from mcp/, copied to the folder mcp
# next to the program, where the service reads them at startup. They are
# copied at every build too; the README.md of the folder goes along and is
# not read.
add_custom_target(ev-charging-mcp-tools ALL
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${PROJECT_SOURCE_DIR}/mcp"
        "$<TARGET_FILE_DIR:ev-charging-service>/mcp"
    COMMENT "Copying the MCP tool descriptions to the folder mcp next to the program"
    VERBATIM)
add_dependencies(ev-charging-service ev-charging-mcp-tools)

# The folders of the Visual Studio solution: the program and the copies of
# its files in Service, the modules in Service/Modules.
set_target_properties(ev-charging-service ev-charging-ui ev-charging-profiles ev-charging-mcp-tools
    PROPERTIES FOLDER "Service")
set_target_properties(application composition domain http infrastructure ocpp text
    PROPERTIES FOLDER "Service/Modules")
