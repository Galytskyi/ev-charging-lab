# text: UTF-8 text at the boundaries of the system, shared by the service
# and the station program: the conversion between UTF-8 and UTF-16 on
# Windows, the environment variables, the console in UTF-8 and the log,
# one UTF-8 line for each event. It uses the standard library and the
# Windows API only, and no module of the service.

add_library(text STATIC
    console.cpp
    console.h
    environment.cpp
    environment.h
    log.cpp
    log.h
    text_windows.cpp
    text_windows.h)
target_include_directories(text PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(text PRIVATE ev_charging_warnings)

# windows.h without the macros min and max, which break std::min and
# std::max, and without the rarely used parts of the Windows API.
target_compile_definitions(text
    PRIVATE "$<$<PLATFORM_ID:Windows>:NOMINMAX;WIN32_LEAN_AND_MEAN>")
