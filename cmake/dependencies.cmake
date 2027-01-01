# The third-party libraries of the service and the wrapper targets through
# which the code reaches them.
#
# Every library is an unchanged copy in third_party/, so the build takes
# nothing from the network. A library is updated in a change of its own, and the version below
# is updated with it.
#
#   Wrapper target          Library          Version   Copy in
#   third_party::httplib    cpp-httplib      0.72.0    third_party/cpp-httplib
#   third_party::json       nlohmann-json    3.12.0    third_party/nlohmann-json
#   third_party::gtest      GoogleTest       1.18.0    third_party/googletest
#
# The headers of every library are given as system headers. The project
# builds with every warning turned into an error, and the compilers show no
# warnings from system headers, so a warning inside a library cannot stop
# the build.

set(EVC_THIRD_PARTY_DIR "${PROJECT_SOURCE_DIR}/third_party")

# cpp-httplib: the HTTP server, and the WebSocket server and client. It is a
# single header. On Linux it needs the threads library; on Windows the header
# itself asks the linker for the socket library.
find_package(Threads REQUIRED)

add_library(evc_third_party_httplib INTERFACE)
target_include_directories(evc_third_party_httplib SYSTEM
    INTERFACE "${EVC_THIRD_PARTY_DIR}/cpp-httplib")
target_link_libraries(evc_third_party_httplib INTERFACE Threads::Threads)
add_library(third_party::httplib ALIAS evc_third_party_httplib)

# nlohmann-json: reading and writing JSON. It is a single header.
add_library(evc_third_party_json INTERFACE)
target_include_directories(evc_third_party_json SYSTEM
    INTERFACE "${EVC_THIRD_PARTY_DIR}/nlohmann-json/include")
add_library(third_party::json ALIAS evc_third_party_json)

# GoogleTest: the unit tests. It is built from its own CMake project, without
# Google Mock and without installing anything. The tests use the same C
# runtime library as the rest of the project (the shared one on Windows),
# and the libraries are built only when a test needs them.
set(BUILD_GMOCK OFF CACHE BOOL "Build Google Mock" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "Install GoogleTest" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "Use the shared C runtime library" FORCE)
add_subdirectory(
    "${EVC_THIRD_PARTY_DIR}/googletest"
    "${PROJECT_BINARY_DIR}/third_party/googletest"
    EXCLUDE_FROM_ALL)

# GoogleTest gives its headers as ordinary include folders; they are made
# system headers here, for the same reason as above.
foreach(gtest_target IN ITEMS gtest gtest_main)
    get_target_property(gtest_include_dirs ${gtest_target} INTERFACE_INCLUDE_DIRECTORIES)
    set_target_properties(${gtest_target}
        PROPERTIES INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${gtest_include_dirs}")
endforeach()

# The folder of the Visual Studio solution for the third-party projects.
# The other libraries are header-only wrapper targets, which Visual Studio
# shows as no project.
set_target_properties(gtest gtest_main PROPERTIES FOLDER "Third party")

add_library(evc_third_party_gtest INTERFACE)
target_link_libraries(evc_third_party_gtest INTERFACE gtest_main)
add_library(third_party::gtest ALIAS evc_third_party_gtest)
