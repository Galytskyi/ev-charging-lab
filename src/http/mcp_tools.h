#pragma once

// The descriptions of the tools of the MCP endpoint: one JSON file per
// tool, for example mcp/get_station.json:
//
//   {
//     "schema_version": 1,
//     "name": "get_station",
//     "title": "Get a station",
//     "description": "Get one charging station by its id, ...",
//     "inputSchema": {
//       "type": "object",
//       "properties": {
//         "id": { "type": "string", "pattern": "^st-[0-9a-f]{4}$" }
//       },
//       "required": ["id"]
//     },
//     "route": { "method": "GET", "path": "/v1/stations/{id}" },
//     "success_note": "..."
//   }
//
// name is what an AI client calls, title what it shows a person, and
// description what its model reads to pick the tool; inputSchema is the
// JSON Schema of the arguments. route is the route of the API the tool
// calls: a part {id} of its path is the argument id, which must be
// required text with a pattern, so the tool can check it before it builds
// the path. success_note, which may be left out, is a sentence for the
// model that the result of a call carries after the body when the route
// answers with success, such as what to call next.
//
//   file --> JSON? schema_version? name = file name? texts? inputSchema?
//        --> route: a method, a path under /v1/, its parts {...}? --> McpTool
//
// Every file must pass, or the service does not start: a broken
// description stops it, like a wrong setting, with a message that names
// the file and the field. A field this version does not know is ignored.
//

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace ev_charging::http
{
    // The version of the format of tool descriptions this service reads,
    // the field "schema_version". A file of another version is refused.
    //
    constexpr int mcp_tool_schema_version = 1;

    // A tool description that cannot be used. what() is the message for a
    // person, in UTF-8, with the path of the file and, when one field is
    // wrong, the field:
    //
    //   MCP tool mcp/get_station.json: route.path: {id} is not an argument of inputSchema
    //
    class McpToolError : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    // One file of a tool description: its path as UTF-8 text, for the
    // messages and for the name of the file, and its bytes.
    //
    struct McpToolFile
    {
        std::string path;
        std::string content;
    };

    // One argument of a tool, a property of its inputSchema.
    //
    struct McpToolArgument
    {
        std::string name;
        bool in_path = false;  // True when the path of the route holds it as {name}

        // The pattern the text must match, an ECMAScript regular
        // expression; given for every argument of the path.
        //
        std::optional<std::string> pattern;
    };

    // One tool as tools/list gives it and tools/call calls it.
    //
    struct McpTool
    {
        std::string name;
        std::string title;
        std::string description;
        std::string input_schema;                // The inputSchema as compact JSON text, as the file has it
        std::vector<McpToolArgument> arguments;  // The properties of inputSchema, by name
        std::string method;                      // The method of the route: GET, POST, PUT or DELETE
        std::string path;                        // The path of the route, with {name} for an argument
        std::string success_note;                // The sentence after the body of a success; empty for none
    };

    // Reads one tool from the bytes of its file. The name in the file must
    // be the name of the file without ".json". Throws McpToolError when the
    // bytes are not JSON, when the schema version is not
    // mcp_tool_schema_version, or when a field is missing, has the wrong
    // type or breaks its rule.
    //
    McpTool parse_mcp_tool( const McpToolFile& file );

    // Reads every tool of the files and gives them by name. Throws
    // McpToolError for the first file that is wrong, and when two files
    // have the same name.
    //
    std::vector<McpTool> parse_mcp_tools( const std::vector<McpToolFile>& files );
}  // namespace ev_charging::http
