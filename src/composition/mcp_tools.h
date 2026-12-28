#pragma once

// The tools of the MCP endpoint: the files in the folder mcp next to the
// program, where the build copies them from mcp/ of the repository, one
// JSON file per tool. They are read once, before the service starts, like
// the settings and the station profiles: a broken description stops the
// program with code 2 and a message that names the file.
//

#include "http/mcp_tools.h"

#include <filesystem>
#include <string>
#include <vector>

namespace ev_charging::composition
{
    // The name of the folder of the tool files, next to the program.
    //
    constexpr const char* mcp_tool_folder_name = "mcp";

    // The tools the MCP endpoint offers, and the folder they came from.
    //
    struct McpTools
    {
        std::filesystem::path folder;
        std::vector<http::McpTool> tools;  // By name
    };

    // Reads every tool of the files "*.json" of the folder; other files,
    // such as its README.md, are left alone. Throws http::McpToolError,
    // with the file and the field in the message, when the folder cannot
    // be read, holds no tool, or a file is wrong.
    //
    McpTools read_mcp_tools( const std::filesystem::path& folder );

    // Reads every tool of the folder mcp next to the program, as
    // read_mcp_tools does. Throws http::McpToolError also when the folder
    // of the program is not known.
    //
    McpTools read_mcp_tools_of_program();

    // The tools as --check-config prints them, one line that ends with a
    // line break:
    //
    //   MCP tools in <folder>: get_station, list_station_profiles, list_stations
    //
    std::string describe_mcp_tools( const McpTools& tools );
}  // namespace ev_charging::composition
