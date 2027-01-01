// Tests POST /v1/stations against a real server of the service, with the
// built-in profiles of the repository and a station runtime of the test
// that starts no program: the reply is 202 "starting" at once and the
// station is in the list with its place; a taken name, an unknown
// profile, a profile of OCPP 2.0.1, a wrong body, a place that breaks its
// rules, a station past the limit and a failing runtime answer their
// errors.
//

#include "application/language_settings.h"
#include "application/start_station.h"
#include "application/station_list.h"
#include "application/station_runtime.h"
#include "composition/service.h"
#include "infrastructure/paths.h"
#include "infrastructure/station_profiles.h"
#include "infrastructure/system_clock.h"
#include "infrastructure/system_random.h"
#include "running_server.h"

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <httplib.h>
#include <iterator>
#include <nlohmann/json.hpp>
#include <regex>
#include <string>
#include <vector>

namespace
{
    using ev_charging::application::StationRuntimeError;
    using ev_charging::application::StationToStart;
    using ev_charging::test_support::RunningServer;
    using nlohmann::json;

    // The administrator token of the server of the tests.
    //
    const std::string admin_token = "test-admin-token";  // evc: not a secret

    // The field "location" of a body: a point in Kyiv without an address.
    //
    const std::string kyiv = R"("location":{"latitude":50.4501,"longitude":30.5234})";

    // A body with the name and the field "location" with the address
    // given, in JSON text.
    //
    std::string body_with_address( const std::string& name, const std::string& address )
    {
        return json{
            { "name", name },
            { "location", { { "latitude", 50.4501 }, { "longitude", 30.5234 }, { "address", address } } } }
            .dump();
    }

    // The text repeated the number of times given.
    //
    std::string repeated( const std::string& text, const std::size_t times )
    {
        std::string result;
        for ( std::size_t index = 0; index < times; ++index )
        {
            result += text;
        }

        return result;
    }

    // A runtime that starts nothing: it keeps what it was asked to start,
    // and fails when the test says so.
    //
    class TestRuntime final : public ev_charging::application::IStationRuntime
    {
    public:
        void start( const StationToStart& station ) override
        {
            if ( fails )
            {
                throw StationRuntimeError( "the program C:\\evc\\ev-charging-station.exe cannot be started" );
            }

            started.push_back( station );
        }

        void stop( const std::string_view ) override
        {
        }

        bool fails = false;                   // True to fail every start
        std::vector<StationToStart> started;  // The stations it was asked to start
    };

    // The most stations the list of the server of the tests holds.
    //
    constexpr std::size_t max_stations = 5;

    // The server of the service with the built-in profiles, an empty list
    // of at most max_stations stations and the runtime of the test.
    //
    class StartStationRouteTest : public testing::Test
    {
    protected:
        // Sends POST /v1/stations with the body and the administrator
        // token; the status must be the one expected. Gives the body of the
        // reply as JSON.
        //
        json post( const std::string& body, const int expected_status ) const
        {
            const httplib::Result reply = server.send( "POST", "/v1/stations", "Bearer " + admin_token, body );
            EXPECT_TRUE( reply ) << body;
            if ( !reply )
            {
                return json();
            }
            EXPECT_EQ( reply->status, expected_status ) << body << "\n" << reply->body;
            EXPECT_EQ( reply->get_header_value( "Content-Type" ), "application/json; charset=utf-8" );

            return json::parse( reply->body );
        }

        // The station with the id as GET /v1/stations/{id} shows it.
        //
        json station( const std::string& id ) const
        {
            const httplib::Result reply = server.send( "GET", "/v1/stations/" + id, "Bearer " + admin_token );
            EXPECT_TRUE( reply );
            if ( !reply )
            {
                return json();
            }
            EXPECT_EQ( reply->status, 200 ) << reply->body;

            return json::parse( reply->body );
        }

        // The code of the error in a reply body.
        //
        static std::string code_of( const json& reply )
        {
            return reply["error"]["code"].get<std::string>();
        }

        ev_charging::infrastructure::SystemClock clock;
        ev_charging::application::StationList stations{ clock, max_stations };
        TestRuntime runtime;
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
            languages ) };
    };

    // 202 at once with the id, the name, "starting" and the time. The
    // station is in the list with the place of the body, the file the
    // documents use for curl, and its program was asked to start.
    //
    TEST_F( StartStationRouteTest, AnswersStartingAndPutsTheStationInTheList )
    {
        ASSERT_TRUE( server.bound() );
        std::ifstream file( ev_charging::infrastructure::path_from_utf8( EVC_START_STATION_BODY ), std::ios::binary );
        ASSERT_TRUE( file );
        const std::string body( ( std::istreambuf_iterator<char>( file ) ), std::istreambuf_iterator<char>() );

        const json reply = post( body, 202 );

        const std::string id = reply["id"].get<std::string>();
        EXPECT_TRUE( std::regex_match( id, std::regex( "st-[0-9a-f]{4}" ) ) ) << id;
        EXPECT_EQ( reply["name"], "station-kyiv" );
        EXPECT_EQ( reply["state"], "starting" );
        EXPECT_TRUE( std::regex_match(
            reply["created_at"].get<std::string>(), std::regex( "\\d{4}-\\d\\d-\\d\\dT\\d\\d:\\d\\d:\\d\\dZ" ) ) );
        EXPECT_EQ( reply.size(), 4U ) << reply;

        ASSERT_EQ( runtime.started.size(), 1U );
        EXPECT_EQ( runtime.started[0].id, id );
        EXPECT_EQ( runtime.started[0].profile.id, "ac-22-type2" );
        const json shown = station( id );
        EXPECT_EQ( shown["profile"], "ac-22-type2" );
        EXPECT_EQ(
            shown["location"],
            json::parse( R"({"latitude":50.4501,"longitude":30.5234,"address":"вул. Хрещатик, 1, Київ 🔌"})" ) );

        const httplib::Result list = server.send( "GET", "/v1/stations", "Bearer " + admin_token );
        ASSERT_TRUE( list );
        EXPECT_EQ( json::parse( list->body )["stations"][0], shown );
    }

    // A body without a profile takes ac-22-type2; a place without an
    // address shows the address null; a field the service does not know
    // is not read.
    //
    TEST_F( StartStationRouteTest, TakesTheDefaultProfileAndNoAddress )
    {
        const json reply = post( R"({"name":"station-01","colour":"red",)" + kyiv + "}", 202 );

        ASSERT_EQ( runtime.started.size(), 1U );
        EXPECT_EQ( runtime.started[0].profile.id, "ac-22-type2" );
        EXPECT_EQ(
            station( reply["id"].get<std::string>() )["location"],
            json::parse( R"({"latitude":50.4501,"longitude":30.5234,"address":null})" ) );
    }

    // An address in Ukrainian, Russian, French and with an emoji comes
    // back as it was sent; 200 Cyrillic letters, 400 bytes, are taken.
    //
    TEST_F( StartStationRouteTest, KeepsAnAddressInAnyLanguage )
    {
        const std::vector<std::string> addresses = {
            "вул. Хрещатик, 1, Київ",
            "Москва, Тверская улица, 1",
            "Borne à côté de l'église, Paris",
            "🔌 Київ Подъезд Crème",
            repeated( "ж", 200 ) };
        for ( std::size_t index = 0; index < addresses.size(); ++index )
        {
            const json reply = post( body_with_address( "station-" + std::to_string( index ), addresses[index] ), 202 );
            EXPECT_EQ( station( reply["id"].get<std::string>() )["location"]["address"], addresses[index] );
        }
        EXPECT_EQ( stations.stations().size(), addresses.size() );
    }

    // A place that breaks a rule answers 400 invalid_request, and the
    // message names the field and the rule.
    //
    TEST_F( StartStationRouteTest, RefusesAPlaceThatBreaksItsRules )
    {
        const std::vector<std::pair<std::string, std::string>> cases = {
            { R"({"name":"station-01","location":{"latitude":91,"longitude":30}})",
              "The field location.latitude must be a number from -90 to 90." },
            { R"({"name":"station-01","location":{"latitude":-90.5,"longitude":30}})",
              "The field location.latitude must be a number from -90 to 90." },
            { R"({"name":"station-01","location":{"latitude":50,"longitude":-181}})",
              "The field location.longitude must be a number from -180 to 180." },
            { body_with_address( "station-01", repeated( "ж", 201 ) ),
              "The field location.address must be at most 200 characters." },
            { body_with_address( "station-01", repeated( "🔌", 201 ) ),
              "The field location.address must be at most 200 characters." },
            { body_with_address( "station-01", "line\nbreak" ),
              "The field location.address may not hold control characters such as a line break." } };
        for ( const auto& [body, message] : cases )
        {
            const json reply = post( body, 400 );
            EXPECT_EQ( code_of( reply ), "invalid_request" ) << body;
            EXPECT_EQ( reply["error"]["message"], message ) << body;
        }
        EXPECT_TRUE( runtime.started.empty() );
        EXPECT_TRUE( stations.stations().empty() );
    }

    // The second station with a name answers 409 station_name_taken.
    //
    TEST_F( StartStationRouteTest, RefusesANameThatIsTaken )
    {
        post( R"({"name":"station-01",)" + kyiv + "}", 202 );

        EXPECT_EQ(
            code_of( post( R"({"name":"station-01","profile":"ac-7-type2",)" + kyiv + "}", 409 ) ),
            "station_name_taken" );
        EXPECT_EQ( stations.stations().size(), 1U );
    }

    // An unknown profile answers 404 profile_not_found; a profile of OCPP
    // 2.0.1 answers 400 invalid_request.
    //
    TEST_F( StartStationRouteTest, RefusesAnUnknownProfileAndOneOfOcpp201 )
    {
        const json unknown = post( R"({"name":"station-01","profile":"ac-99-none",)" + kyiv + "}", 404 );
        EXPECT_EQ( code_of( unknown ), "profile_not_found" );
        EXPECT_EQ( unknown["error"]["message"], "No station profile with id ac-99-none." );

        EXPECT_EQ(
            code_of( post( R"({"name":"station-01","profile":"dc-150-ccs2",)" + kyiv + "}", 400 ) ),
            "invalid_request" );
        EXPECT_TRUE( runtime.started.empty() );
        EXPECT_TRUE( stations.stations().empty() );
    }

    // A body that is not a JSON object of UTF-8 text, a missing name, a
    // name or a profile that is not text, a name that breaks its rule, and
    // a place that is missing, not an object, or has a field missing or of
    // another type answer 400 invalid_request.
    //
    TEST_F( StartStationRouteTest, RefusesAWrongBody )
    {
        const std::vector<std::string> bodies = {
            "{",
            R"(["station-01"])",
            R"({"profile":"ac-22-type2",)" + kyiv + "}",
            R"({"name":1,)" + kyiv + "}",
            R"({"name":"station-01","profile":null,)" + kyiv + "}",
            R"({"name":"",)" + kyiv + "}",
            R"({"name":"station 01",)" + kyiv + "}",
            R"({"name":"станція-01",)" + kyiv + "}",
            R"({"name":"station-0123456789-0123456789-012",)" + kyiv + "}",
            "{\"name\":\"station-\xff\"," + kyiv + "}",
            R"({"name":"station-01"})",
            R"({"name":"station-01","location":null})",
            R"({"name":"station-01","location":[50.45,30.52]})",
            R"({"name":"station-01","location":{"longitude":30.52}})",
            R"({"name":"station-01","location":{"latitude":50.45}})",
            R"({"name":"station-01","location":{"latitude":"50.45","longitude":30.52}})",
            R"({"name":"station-01","location":{"latitude":50.45,"longitude":true}})",
            R"({"name":"station-01","location":{"latitude":1e400,"longitude":30.52}})",
            R"({"name":"station-01","location":{"latitude":50.45,"longitude":30.52,"address":1}})",
            R"({"name":"station-01","location":{"latitude":50.45,"longitude":30.52,"address":null}})" };
        for ( const std::string& body : bodies )
        {
            EXPECT_EQ( code_of( post( body, 400 ) ), "invalid_request" ) << body;
        }
        EXPECT_TRUE( runtime.started.empty() );
        EXPECT_TRUE( stations.stations().empty() );
    }

    // A station past the limit answers 429 station_limit_reached, and its
    // program is not started.
    //
    TEST_F( StartStationRouteTest, RefusesAStationPastTheLimit )
    {
        for ( std::size_t index = 0; index < max_stations; ++index )
        {
            post( R"({"name":"station-)" + std::to_string( index ) + R"(",)" + kyiv + "}", 202 );
        }

        const json reply = post( R"({"name":"station-extra",)" + kyiv + "}", 429 );

        EXPECT_EQ( code_of( reply ), "station_limit_reached" );
        EXPECT_EQ( runtime.started.size(), max_stations );
        EXPECT_EQ( stations.stations().size(), max_stations );
    }

    // A body with a byte sequence that is not UTF-8, in a text or outside
    // one, answers 400 invalid_request before the JSON is read: a byte
    // that starts no character, a character written too long, a
    // surrogate, a character cut short. An escape for a lone surrogate is
    // valid UTF-8, but stands for no character, and is refused too.
    //
    TEST_F( StartStationRouteTest, RefusesABodyThatIsNotUtf8 )
    {
        const std::string start = R"({"name":"station-01","location":{"latitude":50.45,"longitude":30.52,"address":")";
        const std::vector<std::string> broken = { "Київ\xFF", "\xC0\xAF", "\xED\xA0\x80", "Київ\xD0" };
        for ( const std::string& bytes : broken )
        {
            const json reply = post( start + bytes + "\"}}", 400 );
            EXPECT_EQ( code_of( reply ), "invalid_request" );
            EXPECT_EQ( reply["error"]["message"], "The body is not valid UTF-8." );
        }
        EXPECT_EQ(
            post( R"({"name":"station-01",)" + kyiv + "}\xFF", 400 )["error"]["message"],
            "The body is not valid UTF-8." );

        EXPECT_EQ( code_of( post( start + "\\ud800\"}}", 400 ) ), "invalid_request" );
        EXPECT_TRUE( runtime.started.empty() );
        EXPECT_TRUE( stations.stations().empty() );
    }

    // A body of 65 KiB, valid JSON with the token, answers 413
    // request_too_large, and nothing is started; a body of 64 KiB is read.
    //
    TEST_F( StartStationRouteTest, RefusesABodyAbove64KiB )
    {
        const std::string start = R"({"name":"station-01",)" + kyiv + R"(,"note":")";
        const std::string end = "\"}";
        const std::string large = start + std::string( 65 * 1024 - start.size() - end.size(), 'a' ) + end;
        ASSERT_EQ( large.size(), 65U * 1024U );

        const json reply = post( large, 413 );

        EXPECT_EQ( code_of( reply ), "request_too_large" );
        EXPECT_TRUE( runtime.started.empty() );

        const std::string limit = start + std::string( 64 * 1024 - start.size() - end.size(), 'a' ) + end;
        post( limit, 202 );
        EXPECT_EQ( runtime.started.size(), 1U );
    }

    // A runtime that fails answers 503 station_runtime_unavailable without
    // the details, and the station is not in the list.
    //
    TEST_F( StartStationRouteTest, AnswersUnavailableWhenTheRuntimeFails )
    {
        runtime.fails = true;

        const json reply = post( R"({"name":"station-01",)" + kyiv + "}", 503 );

        EXPECT_EQ( code_of( reply ), "station_runtime_unavailable" );
        EXPECT_EQ( reply.dump().find( "ev-charging-station" ), std::string::npos ) << reply;
        EXPECT_TRUE( stations.stations().empty() );
    }

    // A request with a body to another path is answered by the router of
    // the service too, with its error body.
    //
    TEST_F( StartStationRouteTest, AnswersABodyToAnotherPathWithTheErrorsOfTheService )
    {
        const httplib::Result health = server.send( "POST", "/health", "", "{}" );
        ASSERT_TRUE( health );
        EXPECT_EQ( health->status, 405 );
        EXPECT_EQ( code_of( json::parse( health->body ) ), "method_not_allowed" );

        const httplib::Result nope = server.send( "DELETE", "/v1/nope", "Bearer " + admin_token, "{}" );
        ASSERT_TRUE( nope );
        EXPECT_EQ( nope->status, 404 );
        EXPECT_EQ( code_of( json::parse( nope->body ) ), "route_not_found" );
    }

    // Without the administrator token nothing is started.
    //
    TEST_F( StartStationRouteTest, NeedsTheAdministratorToken )
    {
        const httplib::Result reply = server.send( "POST", "/v1/stations", "", R"({"name":"station-01"})" );

        ASSERT_TRUE( reply );
        EXPECT_EQ( reply->status, 401 );
        EXPECT_TRUE( runtime.started.empty() );
    }
}  // namespace
