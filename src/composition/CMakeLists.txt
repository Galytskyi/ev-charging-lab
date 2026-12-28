# composition: reads the settings, picks the adapters and wires the modules
# into one service. It is the only module that knows all the others.

add_library(composition STATIC
    command_line.cpp
    command_line.h
    mcp_routes.cpp
    mcp_routes.h
    mcp_tools.cpp
    mcp_tools.h
    profiles.cpp
    profiles.h
    service.cpp
    service.h
    settings.cpp
    settings.h
    version_text.cpp
    version_text.h)
target_include_directories(composition PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(composition
    PUBLIC http infrastructure application text
    PRIVATE ev_charging_warnings)
