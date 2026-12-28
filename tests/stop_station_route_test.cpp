// Tests DELETE /v1/stations/{id} against a real server of the service: a
// station is put in its list directly, the runtime of the test stands for
// its program, and a WebSocket client stands for its connection.
//
//   test --> DELETE /v1/stations/st-7f3a --> 202 {"state":"stopping"}
//                 |  the connection of the station: closed with 1000
//                 |  the runtime of the test: stop, held by the test
//                 v
//            GET /v1/stations/st-7f3a --> 404 once the stop is over
//

#include "application/language_settings.h"
#include "application/start_station.h"
#include "application/station_list.h"
#include "application/stop_station.h"
#include "composition/service.h"
#include "held_station_runtime.h"
#include "infrastructure/system_clock.h"
#include "running_server.h"

#include <chrono>
#include <filesystem>
#include <gtest/gtest.h>
#include <httplib.h>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>

namespace
{
    using ev_charging::test_support::HeldStationRuntime;
    using ev_charging::test_support::RunningServer;
    using nlohmann::json;

    // The administrator token and the station of the tests.
    //
    const std::string admin_token = "test-admin-token";      // evc: not a secret
    const std::string station_token = "test-station-token";  // evc: not a secret
    const std::string station_id = "st-7f3a";

    // The service with the station of the tests in its list, on a free
    // port, with the runtime of the test behind its stops.
    //
    class StopStationRouteTest : public testing::Test
    {
    protected:
        StopStationRouteTest()
        {
            EXPECT_EQ(
                stations.add( station_id, "station-01", station_token, {} ),
                ev_charging::application::AddResult::added );
        }

        // A test that failed while it held the runtime lets it go, so the
        // end of the use case does not wait for ever.
        //
        ~StopStationRouteTest() override
        {
            runtime.let_go();
        }

        // Sends the request with the administrator token and gives the
        // body as JSON; the status must be the one expected.
        //
        json send( const std::string& method, const std::string& path, const int expected_status ) const
        {
            const httplib::Result reply = server.send( method, path, "Bearer " + admin_token );
            EXPECT_TRUE( reply ) << method << " " << path;
            if ( !reply )
            {
                return json();
            }
            EXPECT_EQ( reply->status, expected_status ) << method << " " << path << ": " << reply->body;

            return json::parse( reply->body );
        }

        // A WebSocket client with the credentials of the station.
        //
        std::unique_ptr<httplib::ws::WebSocketClient> station_client() const
        {
            auto client = std::make_unique<httplib::ws::WebSocketClient>(
                server.station_url( station_id ), httplib::Headers{ { "Sec-WebSocket-Protocol", "ocpp1.6" } } );
            client->set_basic_auth( station_id, station_token );
            client->set_read_timeout( std::chrono::seconds{ 5 } );

            return client;
        }

        ev_charging::infrastructure::SystemClock clock;
        ev_charging::application::StationList stations{ clock };
        HeldStationRuntime runtime{ stations };
        ev_charging::test_support::NoStationStarter no_starter{ stations };
        ev_charging::application::StationStopper stopper{ stations, runtime, nullptr };
        ev_charging::application::LanguageSettings languages{ std::vector<std::string>() };
        RunningServer server{
            ev_charging::composition::build_router(
                std::filesystem::path(),
                admin_token,
                {},
                stations,
                no_starter.starter,
                stopper,
                languages ),
            ev_charging::composition::build_station_connections( stations ) };
    };

    // 202 at once with the station "stopping", while its program has not
    // ended yet; GET shows it stopping; a second DELETE is 409
    // station_busy. Once the program has ended the station is gone.
    //
    TEST_F( StopStationRouteTest, AnswersStoppingAtOnceAndTakesTheStationOutOfTheList )
    {
        ASSERT_TRUE( server.bound() );
        runtime.hold();

        EXPECT_EQ(
            send( "DELETE", "/v1/stations/st-7f3a", 202 ),
            json::parse( R"({"id":"st-7f3a","name":"station-01","state":"stopping"})" ) );
        EXPECT_EQ( send( "GET", "/v1/stations/st-7f3a", 200 )["state"], "stopping" );
        EXPECT_EQ(
            send( "DELETE", "/v1/stations/st-7f3a", 409 ),
            json::parse(
                R"({"error":{"code":"station_busy","message":"The station st-7f3a is stopping already."}})" ) );

        runtime.wait_for_stops( 1 );
        runtime.let_go();
        stopper.wait_until_done();

        EXPECT_EQ( send( "GET", "/v1/stations/st-7f3a", 404 )["error"]["code"], "station_not_found" );
        EXPECT_EQ( send( "GET", "/v1/stations", 200 ), json::parse( R"({"stations":[]})" ) );
        EXPECT_EQ( runtime.stops().size(), 1u );
    }

    // An unknown id is 404 station_not_found and stops nothing; without
    // the administrator token the route answers 401.
    //
    TEST_F( StopStationRouteTest, AnswersAnUnknownStationWith404AndNeedsTheToken )
    {
        ASSERT_TRUE( server.bound() );

        EXPECT_EQ(
            send( "DELETE", "/v1/stations/st-0000", 404 ),
            json::parse( R"({"error":{"code":"station_not_found","message":"No station with id st-0000."}})" ) );

        const httplib::Result without_token = server.send( "DELETE", "/v1/stations/st-7f3a" );
        ASSERT_TRUE( without_token );
        EXPECT_EQ( without_token->status, 401 );

        stopper.wait_until_done();
        EXPECT_TRUE( runtime.stops().empty() );
        EXPECT_EQ( send( "GET", "/v1/stations/st-7f3a", 200 )["state"], "starting" );
    }

    // The open connection of the station is closed with code 1000 within
    // a second or two of the DELETE, and the station cannot connect again.
    //
    TEST_F( StopStationRouteTest, ClosesTheConnectionOfTheStationWithCode1000 )
    {
        ASSERT_TRUE( server.bound() );
        runtime.hold();
        const auto connection = station_client();
        ASSERT_TRUE( connection->connect() );

        send( "DELETE", "/v1/stations/st-7f3a", 202 );

        const auto deleted_at = std::chrono::steady_clock::now();
        std::string message;
        EXPECT_EQ( connection->read( message ), httplib::ws::Fail );
        EXPECT_LT( std::chrono::steady_clock::now() - deleted_at, std::chrono::seconds( 3 ) );
        EXPECT_EQ( connection->close_status(), httplib::ws::CloseStatus::Normal );

        const httplib::ws::Result again = station_client()->connect();
        EXPECT_FALSE( again );
        EXPECT_EQ( again.status(), 401 );

        runtime.let_go();
    }
}  // namespace
