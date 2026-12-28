# http: the HTTP server, the router, the bodies of replies and errors, the
# check of the administrator token, the replies with the files of the
# page, the request that starts a station and its replies, the languages
# of the page and their setting, the messages of JSON-RPC 2.0, the
# replies of the MCP endpoint and the descriptions of its tools, and the
# WebSocket connections of the stations.
# It uses application, and it is the only module that sees the HTTP library.

add_library(http STATIC
    admin_token.cpp
    admin_token.h
    json_rpc.cpp
    json_rpc.h
    languages.cpp
    languages.h
    mcp.cpp
    mcp.h
    mcp_tools.cpp
    mcp_tools.h
    replies.cpp
    replies.h
    router.cpp
    router.h
    server.cpp
    server.h
    start_station.cpp
    start_station.h
    station_connections.cpp
    station_connections.h
    static_files.cpp
    static_files.h)
target_include_directories(http PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(http
    PUBLIC application
    PRIVATE third_party::httplib third_party::json ev_charging_warnings)
