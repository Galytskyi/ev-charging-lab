# ocpp: the OCPP protocol that a station and the service speak over the
# WebSocket connection of the station. It reads and writes the frames and
# the messages, and turns them into the events of a station of domain, so
# the rest of the service does not depend on the OCPP version.
# It uses domain, the standard library and the JSON library. The frames
# hold their payloads as JSON values, so the users of the module see the
# JSON library too.

add_library(ocpp STATIC
    frame.cpp
    frame.h
    messages_1_6.cpp
    messages_1_6.h
    payload.cpp
    payload.h
    protocol.h
    protocol_1_6.cpp
    protocol_1_6.h
    utc_time.cpp
    utc_time.h)
target_include_directories(ocpp PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(ocpp
    PUBLIC domain third_party::json
    PRIVATE ev_charging_warnings)
