// Tests the read tools of the MCP endpoint against a real server of the
// service, with the tools of mcp/ of the repository, its built-in station
// profiles and two stations put in its list directly. The main promise is
// checked by a direct comparison: the result of each tool holds the very
// body its route of the API gives, and an error of the API is an error of
// the tool.
//
//   test --> POST /mcp tools/call list_stations {}  --> content: the body
//   test --> GET /v1/stations                       --> the same body
//

#include "application/language_settings.h"
#include "application/station_list.h"
#include "composition/mcp_tools.h"
#include "composition/service.h"
#include "infrastructure/paths.h"
#include "infrastructure/station_profiles.h"
#include "infrastructure/system_clock.h"
#include "running_server.h"

#include <filesystem>
#include <gtest/gtest.h>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

namespace
{
    using ev_charging::test_support::RunningServer;
    using nlohmann::json;

    // The administrator token of the tests.
    //
    const std::string admin_token = "test-admin-token";  // evc: not a secret

    // The built-in profiles of the repository.
    //
    std::vector<ev_charging::domain::StationProfile> built_in_profiles()
    {
        return ev_charging::infrastructure::read_station_profiles(
            ev_charging::infrastructure::path_from_utf8( EVC_BUILT_IN_PROFILES ) );
    }

    // The tools of mcp/ of the repository.
    //
    std::vector<ev_charging::http::McpTool> repository_tools()
    {
        return ev_charging::composition::read_mcp_tools(
                   ev_charging::infrastructure::path_from_utf8( EVC_REPOSITORY_MCP_TOOLS ) )
            .tools;
    }

    // The service with the tools of the repository and two stations, one
    // of them with a place whose address has letters of several languages,
    // on a free port.
    //
    class McpReadToolsTest : public testing::Test
    {
    protected:
        McpReadToolsTest()
        {
            const std::vector<ev_charging::domain::StationProfile> profiles = built_in_profiles();
            EXPECT_EQ(
                stations.add(
                    "st-7f3a",
                    "Kyiv-01",
                    "token-1",  // evc: not a secret
                    profiles.at( 1 ),
                    ev_charging::domain::StationLocation{ 50.4501, 30.5234, "вул. Хрещатик, 1, Київ 🔌" } ),
                ev_charging::application::AddResult::added );
            EXPECT_EQ(
                stations.add( "st-00b1", "Evry-02", "token-2", profiles.at( 2 ) ),  // evc: not a secret
                ev_charging::application::AddResult::added );
        }

        // Sends the JSON-RPC message to /mcp with the token and gives the
        // body of the reply as JSON; a JSON-RPC reply is always 200.
        //
        json call( const std::string& message ) const
        {
            const httplib::Result reply = server.send( "POST", "/mcp", "Bearer " + admin_token, message );
            EXPECT_TRUE( reply ) << message;
            if ( !reply )
            {
                return json();
            }
            EXPECT_EQ( reply->status, 200 ) << message << ": " << reply->body;

            return json::parse( reply->body );
        }

        // The result of tools/call of the tool with the arguments, given
        // as JSON text.
        //
        json call_tool( const std::string& name, const std::string& arguments ) const
        {
            const json reply = call(
                R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":")" + name + R"(","arguments":)" +
                arguments + "}}" );
            EXPECT_TRUE( reply.contains( "result" ) ) << name << ": " << reply.dump();

            return reply.value( "result", json() );
        }

        // The reply of GET of the path with the token, as a client of the
        // API gets it.
        //
        httplib::Result get( const std::string& path ) const
        {
            httplib::Result reply = server.send( "GET", path, "Bearer " + admin_token );
            EXPECT_TRUE( reply ) << path;

            return reply;
        }

        // Checks that the result of the tool is the body of the route,
        // as text and as structured content, and whether it is an error.
        //
        void
        expect_route_body( const json& result, const std::string& path, const int status, const bool is_error ) const
        {
            const httplib::Result route = get( path );
            ASSERT_TRUE( route );
            EXPECT_EQ( route->status, status ) << path;

            ASSERT_TRUE( result.contains( "content" ) ) << result.dump();
            ASSERT_EQ( result["content"].size(), 1U ) << result.dump();
            EXPECT_EQ( result["content"][0]["type"], "text" );
            EXPECT_EQ( result["content"][0]["text"], route->body ) << path;
            EXPECT_EQ( result["structuredContent"], json::parse( route->body ) ) << path;
            EXPECT_EQ( result["isError"], is_error ) << path;
        }

        ev_charging::infrastructure::SystemClock clock;
        ev_charging::application::StationList stations{ clock };
        ev_charging::test_support::NoStationStarter no_starter{ stations };
        ev_charging::application::LanguageSettings languages{ std::vector<std::string>() };
        RunningServer server{ ev_charging::composition::build_router(
            std::filesystem::path(),
            admin_token,
            built_in_profiles(),
            stations,
            no_starter.starter,
            no_starter.stopper,
            languages,
            repository_tools() ) };
    };

    // tools/list gives the three read tools and the tools that start and
    // stop a station by name, each with its title, its description and
    // the inputSchema of its file.
    //
    TEST_F( McpReadToolsTest, ListsTheToolsByName )
    {
        ASSERT_TRUE( server.bound() );

        const json tools = call( R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})" )["result"]["tools"];
        ASSERT_EQ( tools.size(), 5U ) << tools.dump();
        EXPECT_EQ( tools[0]["name"], "get_station" );
        EXPECT_EQ( tools[1]["name"], "list_station_profiles" );
        EXPECT_EQ( tools[2]["name"], "list_stations" );
        EXPECT_EQ( tools[3]["name"], "start_station" );
        EXPECT_EQ( tools[4]["name"], "stop_station" );
        for ( const json& tool : tools )
        {
            EXPECT_EQ( tool.size(), 4U ) << tool.dump();
            EXPECT_FALSE( tool.value( "title", "" ).empty() ) << tool.dump();
            EXPECT_FALSE( tool.value( "description", "" ).empty() ) << tool.dump();
            EXPECT_EQ( tool["inputSchema"]["type"], "object" ) << tool.dump();
        }
        EXPECT_EQ(
            tools[0]["inputSchema"],
            json::parse( R"({"type":"object","properties":{"id":{"type":"string","pattern":"^st-[0-9a-f]{4}$",)"
                         R"("description":"The id of the station: st- and 4 hexadecimal digits in lower case, )"
                         R"(such as st-7f3a"}},"required":["id"]})" ) );
    }

    // Each tool gives the very body of its route, with the token of the
    // request to /mcp: without it, the guard of /v1/ would answer 401.
    //
    TEST_F( McpReadToolsTest, GivesTheBodyOfItsRoute )
    {
        ASSERT_TRUE( server.bound() );

        expect_route_body( call_tool( "list_station_profiles", "{}" ), "/v1/station-profiles", 200, false );
        expect_route_body( call_tool( "list_stations", "{}" ), "/v1/stations", 200, false );
        expect_route_body( call_tool( "get_station", R"({"id":"st-7f3a"})" ), "/v1/stations/st-7f3a", 200, false );
        expect_route_body( call_tool( "get_station", R"({"id":"st-00b1"})" ), "/v1/stations/st-00b1", 200, false );

        // Both stations, with the letters of the address as they are.
        const json listed = call_tool( "list_stations", "{}" )["structuredContent"]["stations"];
        ASSERT_EQ( listed.size(), 2U );
        EXPECT_EQ( listed[0]["id"], "st-7f3a" );
        EXPECT_EQ( listed[0]["location"]["address"], "вул. Хрещатик, 1, Київ 🔌" );
        EXPECT_EQ( listed[1]["id"], "st-00b1" );
    }

    // A tool without arguments, and one with arguments its schema does not
    // name, gives the same body: the other arguments are not read.
    //
    TEST_F( McpReadToolsTest, ReadsOnlyTheArgumentsOfItsSchema )
    {
        ASSERT_TRUE( server.bound() );

        const json without_arguments =
            call( R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"list_stations"}})" )["result"];
        expect_route_body( without_arguments, "/v1/stations", 200, false );
        expect_route_body(
            call_tool( "list_stations", R"({"state":"online","id":"st-7f3a"})" ), "/v1/stations", 200, false );
        expect_route_body(
            call_tool( "get_station", R"({"id":"st-7f3a","name":"other"})" ), "/v1/stations/st-7f3a", 200, false );
    }

    // An error of the route, an id that no station has, is an error of the
    // tool with the error body of the API, its code and its message.
    //
    TEST_F( McpReadToolsTest, GivesAnErrorOfTheApiAsAnErrorOfTheTool )
    {
        ASSERT_TRUE( server.bound() );

        const json result = call_tool( "get_station", R"({"id":"st-0000"})" );
        expect_route_body( result, "/v1/stations/st-0000", 404, true );
        EXPECT_EQ( result["structuredContent"]["error"]["code"], "station_not_found" );
        EXPECT_FALSE( result["structuredContent"]["error"].value( "message", "" ).empty() );
    }

    // An id that is missing, not text, or not of the pattern is an error
    // of the tool invalid_request that names the field; no path is built
    // from it, so "st-7f3a/events" does not reach the event log.
    //
    TEST_F( McpReadToolsTest, RefusesAWrongIdAsAnErrorOfTheTool )
    {
        ASSERT_TRUE( server.bound() );

        const std::vector<std::pair<std::string, std::string>> cases = {
            { "{}", "The field id is required." },
            { R"({"id":7})", "The field id must be text." },
            { R"({"id":null})", "The field id must be text." },
            { R"({"id":"ST-7F3A"})", "The field id must match ^st-[0-9a-f]{4}$." },
            { R"({"id":"st-7f3a/events"})", "The field id must match ^st-[0-9a-f]{4}$." },
            { R"({"id":"../../health"})", "The field id must match ^st-[0-9a-f]{4}$." },
            { R"({"id":"st-7f3а"})", "The field id must match ^st-[0-9a-f]{4}$." },
        };
        for ( const auto& [arguments, message] : cases )
        {
            const json result = call_tool( "get_station", arguments );
            EXPECT_EQ( result["isError"], true ) << arguments;
            EXPECT_EQ(
                result["structuredContent"],
                json( { { "error", { { "code", "invalid_request" }, { "message", message } } } } ) )
                << arguments;
            EXPECT_EQ( json::parse( result["content"][0]["text"].get<std::string>() ), result["structuredContent"] )
                << arguments;
        }
    }

    // A name that no tool has, and arguments that are not an object, are
    // errors of JSON-RPC -32602, not of a tool.
    //
    TEST_F( McpReadToolsTest, RefusesAnUnknownToolAndArgumentsThatAreNoObject )
    {
        ASSERT_TRUE( server.bound() );

        EXPECT_EQ(
            call( R"({"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"start_everything"}})" ),
            json::parse(
                R"({"jsonrpc":"2.0","id":2,"error":{"code":-32602,"message":"No tool is named start_everything."}})" ) );
        EXPECT_EQ(
            call(
                R"({"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"get_station","arguments":["st-7f3a"]}})" ),
            json::parse( R"({"jsonrpc":"2.0","id":3,"error":{"code":-32602,)"
                         R"("message":"The arguments of tools/call must be an object."}})" ) );
    }
}  // namespace
