# Copies the program into a folder of its own with one station profile
# next to it, for the tests of the program with a profile that the
# repository does not ship, such as a broken one. The service reads its
# profiles from the folder profiles next to the program, so the copy reads
# only this profile. With MCP_TOOL, the copy also gets that one tool
# description in the folder mcp next to it, for the tests of a broken
# description; without it, the copy has no folder mcp.
#
#   cmake -D PROGRAM=<file> -D FOLDER=<folder of the copy>
#         -D PROFILE=<profile file> [-D MCP_TOOL=<tool file>]
#         -P copy_program_with_profile.cmake
#
# The folder is emptied first, so nothing of an earlier run stays.

foreach(required PROGRAM FOLDER PROFILE)
    if(NOT DEFINED ${required})
        message(FATAL_ERROR "copy_program_with_profile.cmake needs -D ${required}=...")
    endif()
endforeach()

file(REMOVE_RECURSE "${FOLDER}")
file(MAKE_DIRECTORY "${FOLDER}/profiles")
file(COPY "${PROGRAM}" DESTINATION "${FOLDER}")
file(COPY "${PROFILE}" DESTINATION "${FOLDER}/profiles")
if(DEFINED MCP_TOOL)
    file(MAKE_DIRECTORY "${FOLDER}/mcp")
    file(COPY "${MCP_TOOL}" DESTINATION "${FOLDER}/mcp")
endif()

message(STATUS "the program and the profile ${PROFILE} are in ${FOLDER}")
