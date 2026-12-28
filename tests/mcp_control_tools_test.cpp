// Tests the tools of the MCP endpoint that start and stop a station,
// against a real server of the service with the tools of mcp/ of the
// repository, its built-in station profiles, a list of at most 20
// stations and a station runtime of the test that starts no program. The
// main promise is that a tool goes round no check of the API: each
// refusal of a tool is compared with the reply of POST /v1/stations to
// the same body, and a request to /mcp without the token starts nothing.
//
//   test --> POST /mcp tools/call start_station {...} --> 202 "starting"
//   test --> POST /v1/stations {...}                  --> the same refusal
//   test --> POST /mcp tools/call stop_station {id}   --> 202 "stopping"
//

#include "application/language_settings.h"
#include "application/start_station.h"
#include "application/station_list.h"
#include "application/station_runtime.h"
#include "application/stop_station.h"
#include "composition/mcp_tools.h"
#include "composition/service.h"
#include "held_station_runtime.h"
#include "infrastructure/paths.h"
#include "infrastructure/station_profiles.h"
#include "infrastructure/system_clock.h"
#include "infrastructure/system_random.h"
#include "running_server.h"

#include <cstddef>
#include <filesystem>
#include <gtest/gtest.h>
#include <httplib.h>
#include <mutex>
#include <nlohmann/json.hpp>
#include <regex>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    using ev_charging::application::StationRuntimeError;
    using ev_charging::application::StationToStart;
    using ev_charging::test_support::RunningServer;
    using nlohmann::json;

    // The administrator token of the tests.
    //
    const std::string admin_token = "test-admin-token";  // evc: not a secret

    // The most stations the list of the server of the tests holds, the
    // value EVC_MAX_STATIONS has when it is not set.
    //
    constexpr std::size_t max_stations = 20;

    // The address of the station of the tests, in Ukrainian.
    //
    const std::string kyiv_address = "Київ, Хрещатик";

    // The arguments of start_station, which are also the body of
    // POST /v1/stations: the name and a place in Kyiv with the address.
    //
    json start_arguments( const std::string& name )
    {
        return json{
            { "name", name },
            { "location", { { "latitude", 50.4501 }, { "longitude", 30.5234 }, { "address", kyiv_address } } } };
    }

    // The tools of mcp/ of the repository.
    //
    std::vector<ev_charging::http::McpTool> repository_tools()
    {
        return ev_charging::composition::read_mcp_tools(
                   ev_charging::infrastructure::path_from_utf8( EVC_REPOSITORY_MCP_TOOLS ) )
            .tools;
    }

    // A runtime that starts no program: it keeps what it was asked to
    // start and fails when the test says so; its stops are those of a
    // held runtime, which the test can hold as a program that takes its
    // time to end.
    //
    class TestRuntime final : public ev_charging::application::IStationRuntime
    {
    public:
        explicit TestRuntime( const ev_charging::application::StationList& stations ) : stops( stations )
        {
        }

        void start( const StationToStart& station ) override
        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            if ( fails_ )
            {
                throw StationRuntimeError( "the tests start no station program" );
            }
            started_.push_back( station );
        }

        void stop( const std::string_view station_id ) override
        {
            stops.stop( station_id );
        }

        // Makes every later start fail.
        //
        void fail()
        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            fails_ = true;
        }

        // The stations it was asked to start, in their order.
        //
        std::vector<StationToStart> started()
        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            return started_;
        }

        ev_charging::test_support::HeldStationRuntime stops;  // Stands for the end of each program

    private:
        std::mutex mutex_;  // Guards fails_ and started_: the server starts on a thread of its own
        bool fails_ = false;
        std::vector<StationToStart> started_;
    };

    // The service with the tools of the repository and an empty list of
    // at most max_stations stations, on a free port.
    //
    class McpControlToolsTest : public testing::Test
    {
    protected:
        // A test that failed while it held the runtime lets it go, so the
        // end of the stopper does not wait for ever.
        //
        ~McpControlToolsTest() override
        {
            runtime.stops.let_go();
        }

        // Sends the body to the path with the authorization given and
        // gives the reply; a reply that did not come fails the test.
        //
        httplib::Result
        send( const std::string& method, const std::string& path, const std::string& authorization, const json& body )
            const
        {
            httplib::Result reply = server.send( method, path, authorization, body.is_null() ? "" : body.dump() );
            EXPECT_TRUE( reply ) << method << " " << path;

            return reply;
        }

        // The result of tools/call of the tool with the arguments, sent
        // with the administrator token; a JSON-RPC reply is always 200.
        //
        json call_tool( const std::string& name, const json& arguments ) const
        {
            const json message = {
                { "jsonrpc", "2.0" },
                { "id", 1 },
                { "method", "tools/call" },
                { "params", { { "name", name }, { "arguments", arguments } } } };
            const httplib::Result reply = send( "POST", "/mcp", "Bearer " + admin_token, message );
            if ( !reply )
            {
                return json();
            }
            EXPECT_EQ( reply->status, 200 ) << reply->body;
            const json parsed = json::parse( reply->body );
            EXPECT_TRUE( parsed.contains( "result" ) ) << name << ": " << parsed.dump();

            return parsed.value( "result", json() );
        }

        // The reply of the route to the request with the administrator
        // token: its status and its body.
        //
        struct RouteReply
        {
            int status = 0;
            std::string body;
        };

        RouteReply route( const std::string& method, const std::string& path, const json& body = json() ) const
        {
            const httplib::Result reply = send( method, path, "Bearer " + admin_token, body );
            if ( !reply )
            {
                return RouteReply();
            }

            return RouteReply{ reply->status, reply->body };
        }

        // Checks that the tool refuses the arguments with the error code
        // given, and with the very error body that POST /v1/stations gives
        // to them as its body.
        //
        void expect_start_refused_as_the_route( const json& arguments, const std::string& code ) const
        {
            const json result = call_tool( "start_station", arguments );
            const RouteReply reply = route( "POST", "/v1/stations", arguments );

            EXPECT_GE( reply.status, 400 ) << arguments.dump();
            EXPECT_EQ( result["isError"], true ) << arguments.dump();
            ASSERT_EQ( result["content"].size(), 1U ) << result.dump();
            EXPECT_EQ( result["content"][0]["text"], reply.body ) << arguments.dump();
            EXPECT_EQ( result["structuredContent"]["error"]["code"], code ) << result.dump();
            EXPECT_FALSE( result["structuredContent"]["error"].value( "message", "" ).empty() ) << result.dump();
        }

        // Starts the station with the name through the tool, which must
        // succeed, and gives its id.
        //
        std::string start( const std::string& name ) const
        {
            const json result = call_tool( "start_station", start_arguments( name ) );
            EXPECT_EQ( result["isError"], false ) << result.dump();

            return result["structuredContent"].value( "id", "" );
        }

        ev_charging::infrastructure::SystemClock clock;
        ev_charging::application::StationList stations{ clock, max_stations };
        TestRuntime runtime{ stations };
        ev_charging::infrastructure::SystemRandom random;
        const std::vector<ev_charging::domain::StationProfile> profiles =
            ev_charging::infrastructure::read_station_profiles(
                ev_charging::infrastructure::path_from_utf8( EVC_BUILT_IN_PROFILES ) );
        ev_charging::application::StationStopper stopper{ stations, runtime, nullptr };
        ev_charging::application::StationStarter
            starter{ stations, profiles, runtime, random, ev_charging::test_support::program_stop_of( stopper ) };
        ev_charging::application::LanguageSettings languages{ std::vector<std::string>() };
        RunningServer server{ ev_charging::composition::build_router(
            std::filesystem::path(),
            admin_token,
            profiles,
            stations,
            starter,
            stopper,
            languages,
            repository_tools() ) };
    };

    // start_station answers at once: the body of the 202 of the route,
    // with the station "starting", then the note that says to call
    // get_station. The station is in the list with its place, and its
    // program was asked to start.
    //
    TEST_F( McpControlToolsTest, StartsAStation )
    {
        ASSERT_TRUE( server.bound() );
        json arguments = start_arguments( "Kyiv-01" );
        arguments["profile"] = "dc-50-multi";

        const json result = call_tool( "start_station", arguments );

        EXPECT_EQ( result["isError"], false ) << result.dump();
        const json station = result["structuredContent"];
        const std::string id = station.value( "id", "" );
        EXPECT_TRUE( std::regex_match( id, std::regex( "st-[0-9a-f]{4}" ) ) ) << id;
        EXPECT_EQ( station["name"], "Kyiv-01" );
        EXPECT_EQ( station["state"], "starting" );
        EXPECT_TRUE( station.contains( "created_at" ) );
        ASSERT_EQ( result["content"].size(), 2U ) << result.dump();
        EXPECT_EQ( json::parse( result["content"][0]["text"].get<std::string>() ), station );
        EXPECT_EQ( result["content"][1]["type"], "text" );
        EXPECT_EQ(
            result["content"][1]["text"],
            "The station is starting. Call get_station with its id to see when it is online." );

        const std::vector<StationToStart> started = runtime.started();
        ASSERT_EQ( started.size(), 1U );
        EXPECT_EQ( started[0].id, id );
        EXPECT_EQ( started[0].name, "Kyiv-01" );
        EXPECT_EQ( started[0].profile.id, "dc-50-multi" );

        const json shown = call_tool( "get_station", { { "id", id } } )["structuredContent"];
        EXPECT_EQ( shown["state"], "starting" );
        EXPECT_EQ( shown["profile"], "dc-50-multi" );
        EXPECT_EQ( shown["location"], arguments["location"] );
    }

    // The address with Cyrillic letters reaches the list as it is, byte
    // for byte, and the route shows it the same.
    //
    TEST_F( McpControlToolsTest, KeepsTheLettersOfTheAddress )
    {
        ASSERT_TRUE( server.bound() );

        const std::string id = start( "Kyiv-02" );

        const auto station = stations.find( id );
        ASSERT_TRUE( station );
        ASSERT_TRUE( station->location );
        const std::string address = station->location->address.value_or( "" );
        EXPECT_EQ( address, kyiv_address );
        EXPECT_EQ(
            address,
            "\xd0\x9a\xd0\xb8\xd1\x97\xd0\xb2, "
            "\xd0\xa5\xd1\x80\xd0\xb5\xd1\x89\xd0\xb0\xd1\x82\xd0\xb8\xd0\xba" );
        const RouteReply reply = route( "GET", "/v1/stations/" + id );
        EXPECT_EQ( reply.status, 200 );
        EXPECT_EQ( json::parse( reply.body )["location"]["address"], kyiv_address );
    }

    // stop_station answers at once with the station "stopping" and the
    // note; a second stop while the program has not ended is
    // station_busy. Once it has ended, the station is gone.
    //
    TEST_F( McpControlToolsTest, StopsAStation )
    {
        ASSERT_TRUE( server.bound() );
        const std::string id = start( "Kyiv-03" );
        runtime.stops.hold();

        const json result = call_tool( "stop_station", { { "id", id } } );

        EXPECT_EQ( result["isError"], false ) << result.dump();
        EXPECT_EQ(
            result["structuredContent"], json( { { "id", id }, { "name", "Kyiv-03" }, { "state", "stopping" } } ) );
        ASSERT_EQ( result["content"].size(), 2U ) << result.dump();
        EXPECT_EQ(
            result["content"][1]["text"],
            "The station is stopping. Call list_stations to see when it has left the list." );

        const json again = call_tool( "stop_station", { { "id", id } } );
        EXPECT_EQ( again["isError"], true );
        EXPECT_EQ( again["structuredContent"]["error"]["code"], "station_busy" );
        ASSERT_EQ( again["content"].size(), 1U ) << again.dump();

        runtime.stops.wait_for_stops( 1 );
        runtime.stops.let_go();
        stopper.wait_until_done();

        EXPECT_EQ(
            call_tool( "list_stations", json::object() )["structuredContent"], json::parse( R"({"stations":[]})" ) );
        EXPECT_EQ(
            call_tool( "get_station", { { "id", id } } )["structuredContent"]["error"]["code"], "station_not_found" );
    }

    // An id that no station has, and one that is not of the pattern, are
    // errors of the tool, and no stop is asked of the runtime.
    //
    TEST_F( McpControlToolsTest, RefusesToStopAStationThatIsNotThere )
    {
        ASSERT_TRUE( server.bound() );

        const json unknown = call_tool( "stop_station", { { "id", "st-0000" } } );
        EXPECT_EQ( unknown["isError"], true );
        EXPECT_EQ( unknown["structuredContent"]["error"]["code"], "station_not_found" );
        EXPECT_EQ( unknown["content"][0]["text"], route( "DELETE", "/v1/stations/st-0000" ).body );

        const json wrong = call_tool( "stop_station", { { "id", "st-0000/../st-0001" } } );
        EXPECT_EQ( wrong["isError"], true );
        EXPECT_EQ(
            wrong["structuredContent"],
            json::parse(
                R"({"error":{"code":"invalid_request","message":"The field id must match ^st-[0-9a-f]{4}$."}})" ) );

        stopper.wait_until_done();
        EXPECT_TRUE( runtime.stops.stops().empty() );
    }

    // The 21st station is station_limit_reached, as POST /v1/stations
    // answers it, and is not started.
    //
    TEST_F( McpControlToolsTest, RefusesAStationPastTheLimit )
    {
        ASSERT_TRUE( server.bound() );
        for ( std::size_t index = 1; index <= max_stations; ++index )
        {
            EXPECT_FALSE( start( "station-" + std::to_string( index ) ).empty() ) << index;
        }

        expect_start_refused_as_the_route( start_arguments( "station-21" ), "station_limit_reached" );

        EXPECT_EQ( runtime.started().size(), max_stations );
        EXPECT_EQ( call_tool( "list_stations", json::object() )["structuredContent"]["stations"].size(), max_stations );
    }

    // A name that another station has is station_name_taken, as
    // POST /v1/stations answers it.
    //
    TEST_F( McpControlToolsTest, RefusesATakenName )
    {
        ASSERT_TRUE( server.bound() );
        start( "Kyiv-04" );

        expect_start_refused_as_the_route( start_arguments( "Kyiv-04" ), "station_name_taken" );

        EXPECT_EQ( runtime.started().size(), 1U );
    }

    // Arguments that break a rule of the route, an unknown profile, a
    // profile of OCPP 2.0.1 and a runtime that cannot start the program
    // are refused as POST /v1/stations refuses them, with the message of
    // the route.
    //
    TEST_F( McpControlToolsTest, RefusesWhatTheRouteRefuses )
    {
        ASSERT_TRUE( server.bound() );

        expect_start_refused_as_the_route( json::object(), "invalid_request" );
        expect_start_refused_as_the_route( start_arguments( "Kyiv 05" ), "invalid_request" );
        expect_start_refused_as_the_route( start_arguments( std::string( 33, 'a' ) ), "invalid_request" );
        expect_start_refused_as_the_route( { { "name", "Kyiv-05" } }, "invalid_request" );
        json far_north = start_arguments( "Kyiv-05" );
        far_north["location"]["latitude"] = 91;
        expect_start_refused_as_the_route( far_north, "invalid_request" );
        json long_address = start_arguments( "Kyiv-05" );
        long_address["location"]["address"] = std::string( 201, 'a' );
        expect_start_refused_as_the_route( long_address, "invalid_request" );
        json unknown_profile = start_arguments( "Kyiv-05" );
        unknown_profile["profile"] = "ac-1000";
        expect_start_refused_as_the_route( unknown_profile, "profile_not_found" );
        json newer_protocol = start_arguments( "Kyiv-05" );
        newer_protocol["profile"] = "dc-150-ccs2";
        expect_start_refused_as_the_route( newer_protocol, "invalid_request" );

        const json result = call_tool( "start_station", start_arguments( "Kyiv 05" ) );
        EXPECT_EQ(
            result["structuredContent"]["error"]["message"],
            "The field name must be 1 to 32 characters: Latin letters, digits and -." );

        runtime.fail();
        expect_start_refused_as_the_route( start_arguments( "Kyiv-05" ), "station_runtime_unavailable" );

        EXPECT_TRUE( runtime.started().empty() );
        EXPECT_EQ( call_tool( "list_stations", json::object() )["structuredContent"]["stations"].size(), 0U );
    }

    // Without the administrator token, or with another one, /mcp answers
    // 401 before it reads the message, and no station is started.
    //
    TEST_F( McpControlToolsTest, StartsNothingWithoutTheToken )
    {
        ASSERT_TRUE( server.bound() );
        const json message = {
            { "jsonrpc", "2.0" },
            { "id", 1 },
            { "method", "tools/call" },
            { "params", { { "name", "start_station" }, { "arguments", start_arguments( "Kyiv-06" ) } } } };

        for ( const std::string& authorization : { std::string(), std::string( "Bearer other-token" ) } )
        {
            const httplib::Result reply = send( "POST", "/mcp", authorization, message );
            ASSERT_TRUE( reply );
            EXPECT_EQ( reply->status, 401 ) << authorization;
            EXPECT_EQ( json::parse( reply->body )["error"]["code"], "unauthorized" );
        }

        EXPECT_TRUE( runtime.started().empty() );
        EXPECT_TRUE( stations.stations().empty() );
    }
}  // namespace
