// Tests the reading of the descriptions of the MCP tools: the files of
// mcp/ of the repository are read as they are, and a description that
// breaks a rule is refused with a message that names the file and the
// field, so the service does not start with it.
//
//   {"schema_version":1,"name":"get_station",...} --> McpTool
//   {"schema_version":2,...}                       --> McpToolError
//

#include "composition/mcp_tools.h"
#include "http/mcp_tools.h"
#include "infrastructure/paths.h"

#include <cstddef>
#include <filesystem>
#include <gtest/gtest.h>
#include <optional>
#include <string>
#include <vector>

namespace
{
    using ev_charging::http::McpTool;
    using ev_charging::http::McpToolError;
    using ev_charging::http::McpToolFile;
    using ev_charging::http::parse_mcp_tool;

    // A description of a tool that passes every check, as the file
    // mcp/get_one.json would hold it.
    //
    const std::string good_tool = R"({
        "schema_version": 1,
        "name": "get_one",
        "title": "Get one",
        "description": "Get one station.",
        "inputSchema": {
          "type": "object",
          "properties": {
            "id": { "type": "string", "pattern": "^st-[0-9a-f]{4}$" },
            "detail": { "type": "boolean" }
          },
          "required": ["id"]
        },
        "route": { "method": "GET", "path": "/v1/stations/{id}" }
      })";

    // The good description with the text "from" replaced by "to" once.
    //
    std::string changed( const std::string& from, const std::string& to )
    {
        std::string text = good_tool;
        const std::size_t place = text.find( from );
        EXPECT_NE( place, std::string::npos ) << from;
        if ( place != std::string::npos )
        {
            text.replace( place, from.size(), to );
        }

        return text;
    }

    // The message of the error the description in the file mcp/get_one.json
    // gets; empty when it is read.
    //
    std::string error_of( const std::string& content, const std::string& path = "mcp/get_one.json" )
    {
        try
        {
            parse_mcp_tool( McpToolFile{ path, content } );
        }
        catch ( const McpToolError& error )
        {
            return error.what();
        }

        return std::string();
    }

    // The good description gives its fields, its schema as compact JSON in
    // the order of the file, and its arguments with the one of the path
    // marked.
    //
    TEST( McpTools, ReadsADescription )
    {
        const McpTool tool = parse_mcp_tool( McpToolFile{ "mcp/get_one.json", good_tool } );

        EXPECT_EQ( tool.name, "get_one" );
        EXPECT_EQ( tool.title, "Get one" );
        EXPECT_EQ( tool.description, "Get one station." );
        EXPECT_EQ( tool.method, "GET" );
        EXPECT_EQ( tool.path, "/v1/stations/{id}" );
        EXPECT_EQ(
            tool.input_schema,
            R"({"type":"object","properties":{"id":{"type":"string","pattern":"^st-[0-9a-f]{4}$"},)"
            R"("detail":{"type":"boolean"}},"required":["id"]})" );
        ASSERT_EQ( tool.arguments.size(), 2U );
        EXPECT_EQ( tool.arguments[0].name, "id" );
        EXPECT_TRUE( tool.arguments[0].in_path );
        EXPECT_EQ( tool.arguments[0].pattern, std::optional<std::string>( "^st-[0-9a-f]{4}$" ) );
        EXPECT_EQ( tool.arguments[1].name, "detail" );
        EXPECT_FALSE( tool.arguments[1].in_path );
        EXPECT_FALSE( tool.arguments[1].pattern.has_value() );
        EXPECT_TRUE( tool.success_note.empty() );
    }

    // A note for after a success is read when it is there, and must be
    // text that is not empty.
    //
    TEST( McpTools, ReadsTheNoteForAfterASuccess )
    {
        const std::string with_note =
            changed( "\"route\": {", "\"success_note\": \"Call get_station next. Київ 🔌\", \"route\": {" );
        EXPECT_EQ(
            parse_mcp_tool( McpToolFile{ "mcp/get_one.json", with_note } ).success_note,
            "Call get_station next. Київ 🔌" );

        const std::string prefix = "MCP tool mcp/get_one.json: ";
        EXPECT_EQ(
            error_of( changed( "\"route\": {", "\"success_note\": \"\", \"route\": {" ) ),
            prefix + "success_note: must not be empty" );
        EXPECT_EQ(
            error_of( changed( "\"route\": {", "\"success_note\": [\"a\"], \"route\": {" ) ),
            prefix + "success_note: must be text" );
    }

    // Each broken field is refused with the file, the field and what is
    // wrong.
    //
    TEST( McpTools, RefusesABrokenDescription )
    {
        const std::string prefix = "MCP tool mcp/get_one.json: ";
        EXPECT_EQ( error_of( "{" ).rfind( prefix + "the file is not valid JSON in UTF-8", 0 ), 0U );
        EXPECT_EQ( error_of( "{\"name\":\"\xff\"}" ).rfind( prefix + "the file is not valid JSON in UTF-8", 0 ), 0U );
        EXPECT_EQ( error_of( "[]" ), prefix + "the file must hold one JSON object" );
        EXPECT_EQ(
            error_of( changed( "\"schema_version\": 1", "\"schema_version\": 2" ) ),
            prefix + "schema_version: 2 is not a version this service reads (1)" );
        EXPECT_EQ(
            error_of( changed( "\"schema_version\": 1,", "" ) ), prefix + "schema_version: the field is required" );
        EXPECT_EQ(
            error_of( changed( "\"name\": \"get_one\"", "\"name\": \"Get-One\"" ) ),
            prefix + "name: \"Get-One\" must be a Latin letter in lower case, then such letters, digits and _, at "
                     "most 64" );
        EXPECT_EQ(
            error_of( good_tool, "mcp/other.json" ),
            "MCP tool mcp/other.json: name: \"get_one\" must be "
            "the name of the file without .json" );
        EXPECT_EQ( error_of( changed( "\"Get one\"", "\"\"" ) ), prefix + "title: must not be empty" );
        EXPECT_EQ( error_of( changed( "\"Get one station.\"", "7" ) ), prefix + "description: must be text" );
        EXPECT_EQ(
            error_of( changed( "\"method\": \"GET\"", "\"method\": \"PATCH\"" ) ),
            prefix + "route.method: \"PATCH\" is not GET, POST, PUT or DELETE" );
        EXPECT_EQ(
            error_of( changed( "/v1/stations/{id}", "/mcp" ) ), prefix + "route.path: \"/mcp\" must start with /v1/" );
        EXPECT_EQ(
            error_of( changed( "/v1/stations/{id}", "/v1/stations?id={id}" ) ),
            prefix + "route.path: \"/v1/stations?id={id}\" must be a path without a query" );
        EXPECT_EQ(
            error_of( changed( "/v1/stations/{id}", "/v1/stations/{id" ) ),
            prefix + "route.path: \"/v1/stations/{id\" has a { without }" );
        EXPECT_EQ(
            error_of( changed( "/v1/stations/{id}", "/v1/stations/{name}" ) ),
            prefix + "route.path: {name} is not a property of inputSchema" );
        EXPECT_EQ(
            error_of( changed( "\"type\": \"object\"", "\"type\": \"array\"" ) ),
            prefix + "inputSchema.type: must be \"object\"" );
        EXPECT_EQ(
            error_of( changed( "\"required\": [\"id\"]", "\"required\": [\"name\"]" ) ),
            prefix + "inputSchema.required: \"name\" is not a property of inputSchema" );
    }

    // An argument of the path must be required text with a pattern that
    // is a valid regular expression, so the tool can check it before it
    // builds the path.
    //
    TEST( McpTools, NeedsAPatternForEveryArgumentOfThePath )
    {
        const std::string prefix = "MCP tool mcp/get_one.json: ";
        EXPECT_EQ(
            error_of( changed( ", \"pattern\": \"^st-[0-9a-f]{4}$\"", "" ) ),
            prefix + "inputSchema.properties.id.pattern: is required for a part of route.path" );
        EXPECT_EQ(
            error_of( changed( "\"^st-[0-9a-f]{4}$\"", "\"^st-[0-9a-f\"" ) ),
            prefix + "inputSchema.properties.id.pattern: is not a valid regular expression" );
        EXPECT_EQ(
            error_of( changed( "{ \"type\": \"string\",", "{ \"type\": \"integer\"," ) ),
            prefix + "inputSchema.properties.id.type: must be \"string\" for a part of route.path" );
        EXPECT_EQ(
            error_of( changed( "\"required\": [\"id\"]", "\"required\": []" ) ),
            prefix + "inputSchema.required: must hold id, a part of route.path" );
    }

    // Two files with the same name of a tool are refused; the tools come
    // sorted by name.
    //
    TEST( McpTools, SortsTheToolsAndRefusesANameTwice )
    {
        const std::string other = R"({"schema_version":1,"name":"a_tool","title":"A","description":"A tool.",)"
                                  R"("inputSchema":{"type":"object"},"route":{"method":"GET","path":"/v1/stations"}})";

        const std::vector<McpTool> tools = ev_charging::http::parse_mcp_tools(
            { McpToolFile{ "mcp/get_one.json", good_tool }, McpToolFile{ "mcp/a_tool.json", other } } );
        ASSERT_EQ( tools.size(), 2U );
        EXPECT_EQ( tools[0].name, "a_tool" );
        EXPECT_TRUE( tools[0].arguments.empty() );
        EXPECT_EQ( tools[1].name, "get_one" );

        try
        {
            ev_charging::http::parse_mcp_tools(
                { McpToolFile{ "mcp/get_one.json", good_tool }, McpToolFile{ "other/get_one.json", good_tool } } );
            ADD_FAILURE() << "the same name twice is read";
        }
        catch ( const McpToolError& error )
        {
            EXPECT_STREQ(
                error.what(), "MCP tool other/get_one.json: name: \"get_one\" is also the name of mcp/get_one.json" );
        }
    }

    // The tools of mcp/ of the repository are read as they are: the three
    // read tools and the tools that start and stop a station, by name,
    // each with a title, a description and its route. Only the tools that
    // change a station carry a note for after a success.
    //
    TEST( McpTools, ReadsTheToolsOfTheRepository )
    {
        const ev_charging::composition::McpTools tools = ev_charging::composition::read_mcp_tools(
            ev_charging::infrastructure::path_from_utf8( EVC_REPOSITORY_MCP_TOOLS ) );

        ASSERT_EQ( tools.tools.size(), 5U );
        const std::vector<std::vector<std::string>> expected = {
            { "get_station", "GET", "/v1/stations/{id}" },
            { "list_station_profiles", "GET", "/v1/station-profiles" },
            { "list_stations", "GET", "/v1/stations" },
            { "start_station", "POST", "/v1/stations" },
            { "stop_station", "DELETE", "/v1/stations/{id}" },
        };
        for ( std::size_t index = 0; index < expected.size(); ++index )
        {
            const McpTool& tool = tools.tools[index];
            EXPECT_EQ( tool.name, expected[index][0] );
            EXPECT_EQ( tool.method, expected[index][1] ) << tool.name;
            EXPECT_EQ( tool.path, expected[index][2] ) << tool.name;
            EXPECT_FALSE( tool.title.empty() ) << tool.name;
            EXPECT_FALSE( tool.description.empty() ) << tool.name;
            EXPECT_EQ( tool.success_note.empty(), tool.method == "GET" ) << tool.name;
        }

        EXPECT_EQ( ev_charging::composition::describe_mcp_tools( tools ).rfind( "MCP tools in ", 0 ), 0U );
        EXPECT_NE(
            ev_charging::composition::describe_mcp_tools( tools ).find(
                ": get_station, list_station_profiles, list_stations, start_station, stop_station\n" ),
            std::string::npos );
    }

    // A folder that is not there, or that holds no tool, is refused.
    //
    TEST( McpTools, RefusesAFolderWithoutTools )
    {
        const std::filesystem::path missing =
            ev_charging::infrastructure::path_from_utf8( EVC_REPOSITORY_MCP_TOOLS ) / "missing";
        EXPECT_THROW( ev_charging::composition::read_mcp_tools( missing ), McpToolError );

        // The folder src of the repository holds no file *.json at its
        // top, only its CMakeLists.txt, README.md and main.cpp.
        EXPECT_THROW(
            ev_charging::composition::read_mcp_tools(
                ev_charging::infrastructure::path_from_utf8( EVC_REPOSITORY_MCP_TOOLS ) / ".." / "src" ),
            McpToolError );
    }
}  // namespace
