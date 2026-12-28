# infrastructure: the adapters behind the ports of application: the station
# runtimes (processes on Windows, containers on Linux), the station
# connections, storage, the reading of the station profiles and of the
# translation files of the page, and the paths of files as UTF-8 text. It
# uses application, ocpp for the messages of the station connections, text
# for the log, and the JSON library for the profile and translation files.

add_library(infrastructure STATIC
    command.cpp
    command.h
    container_station_runtime.cpp
    container_station_runtime.h
    folder_files.cpp
    folder_files.h
    infrastructure.cpp
    locales.cpp
    locales.h
    paths.cpp
    paths.h
    periodic_task.cpp
    periodic_task.h
    process_station_runtime.cpp
    process_station_runtime.h
    station_profiles.cpp
    station_messages.cpp
    station_messages.h
    station_profiles.h
    stop_signal.cpp
    stop_signal.h
    system_clock.cpp
    system_clock.h
    system_random.cpp
    system_random.h)
target_include_directories(infrastructure PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(infrastructure
    PUBLIC application ocpp
    PRIVATE text third_party::json ev_charging_warnings)

# The random bytes of the system come from bcrypt.lib on Windows, a
# library of the system itself.
target_link_libraries(infrastructure
    PRIVATE "$<$<PLATFORM_ID:Windows>:bcrypt>")

# windows.h without the macros min and max, which break std::min and
# std::max, and without the rarely used parts of the Windows API.
target_compile_definitions(infrastructure
    PRIVATE "$<$<PLATFORM_ID:Windows>:NOMINMAX;WIN32_LEAN_AND_MEAN>")
