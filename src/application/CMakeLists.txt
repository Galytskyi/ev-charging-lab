# application: the use cases of the service and the ports (interfaces) they
# need from the outside world. It uses domain only.

add_library(application STATIC
    clock.h
    language_settings.cpp
    language_settings.h
    random_source.h
    start_station.cpp
    start_station.h
    station_event_log.cpp
    station_event_log.h
    station_list.cpp
    station_list.h
    station_runtime.h
    stop_station.cpp
    stop_station.h)
target_include_directories(application PUBLIC "${PROJECT_SOURCE_DIR}/src")
# The use case that stops stations has a thread of its own.
target_link_libraries(application
    PUBLIC domain
    PRIVATE ev_charging_warnings Threads::Threads)
