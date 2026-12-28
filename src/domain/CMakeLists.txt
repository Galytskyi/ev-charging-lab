# domain: stations, charging sessions, their states and rules. It uses the
# standard library only and no other module.

add_library(domain STATIC
    languages.cpp
    languages.h
    station_events.cpp
    station_events.h
    station_location.cpp
    station_location.h
    station_log_event.cpp
    station_log_event.h
    station_profile.cpp
    station_profile.h
    station_state.cpp
    station_state.h
    utf8_text.cpp
    utf8_text.h
    version.cpp
    version.h)
target_include_directories(domain PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(domain PRIVATE ev_charging_warnings)

# The version of the product, from project() in the root CMakeLists.txt.
# version.cpp stops the build when this definition is missing.
target_compile_definitions(domain PRIVATE EVC_PRODUCT_VERSION="${PROJECT_VERSION}")
