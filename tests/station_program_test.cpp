// Tests the station program ev-charging-station against a real server of the
// service: the server with the routes and the station connections of the
// service listens on a free port, a station is put in its list directly,
// and the test starts ev-charging-station with the settings of that station.
//
//   test --> StationList: st-7f3a, ac-22-type2, token
//        --> ev-charging-station (EVC_STATION_ID, EVC_SERVICE_URL,
//                            EVC_STATION_TOKEN, EVC_STATION_PROFILE)
//                 |  WebSocket, OCPP 1.6J
//                 v
//            server --> GET /v1/stations/st-7f3a: online, available
//

#include "application/language_settings.h"
#include "application/station_list.h"
#include "composition/service.h"
#include "infrastructure/paths.h"
#include "infrastructure/station_profiles.h"
#include "infrastructure/system_clock.h"
#include "running_server.h"
#include "station_process.h"

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <functional>
#include <gtest/gtest.h>
#include <httplib.h>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <thread>
#include <vector>

namespace
{
    using ev_charging::infrastructure::path_from_utf8;
    using ev_charging::test_support::RunningServer;
    using ev_charging::test_support::StationProcess;
    using nlohmann::json;

    // The administrator token and the station of the tests.
    //
    const std::string admin_token = "test-admin-token";      // evc: not a secret
    const std::string station_token = "test-station-token";  // evc: not a secret
    const std::string station_id = "st-7f3a";

    // How long the station may take to be online after its start, and how
    // long a stop may take.
    //
    constexpr std::chrono::seconds online_time( 10 );
    constexpr std::chrono::milliseconds stop_time( 5000 );

    // The text of a built-in profile file and the profile read from it.
    //
    std::string profile_text( const std::string& id )
    {
        std::ifstream file(
            path_from_utf8( EVC_BUILT_IN_PROFILES ) / path_from_utf8( id + ".json" ), std::ios::binary );
        return std::string( std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() );
    }

    ev_charging::domain::StationProfile profile_of( const std::string& id )
    {
        return ev_charging::infrastructure::parse_station_profile(
            { path_from_utf8( id + ".json" ), profile_text( id ) } );
    }

    // How many times a piece of text is in a text.
    //
    std::size_t count_of( const std::string& text, const std::string& piece )
    {
        std::size_t count = 0;
        for ( std::size_t at = text.find( piece ); at != std::string::npos; at = text.find( piece, at + 1 ) )
        {
            ++count;
        }

        return count;
    }

    // The service with the station of the tests in its list, on a free
    // port, and the station program started against it.
    //
    class StationProgramTest : public testing::Test
    {
    protected:
        StationProgramTest()
        {
            EXPECT_EQ(
                stations.add( station_id, "station-01", station_token, profile_of( "ac-22-type2" ) ),
                ev_charging::application::AddResult::added );
            std::filesystem::create_directories( output_.parent_path() );
        }

        // The output of the station goes to the output of the test, so the
        // log of the test run shows every frame the program sent and got.
        //
        ~StationProgramTest() override
        {
            std::cout << "--- the output of ev-charging-station ---\n" << output() << "--- end ---\n";
            std::error_code ignored;
            std::filesystem::remove( output_, ignored );
        }

        // Starts ev-charging-station with the settings of the station of the
        // tests.
        //
        std::unique_ptr<StationProcess> start_station() const
        {
            return start_station_at( server.station_url( station_id ) );
        }

        // Starts ev-charging-station with the settings of the station of the
        // tests and the URL given.
        //
        std::unique_ptr<StationProcess> start_station_at( const std::string& service_url ) const
        {
            return std::make_unique<StationProcess>(
                path_from_utf8( EVC_STATION_PROGRAM ),
                std::map<std::string, std::string>{
                    { "EVC_STATION_ID", station_id },
                    { "EVC_SERVICE_URL", service_url },
                    { "EVC_STATION_TOKEN", station_token },
                    { "EVC_STATION_PROFILE", profile_text( "ac-22-type2" ) } },
                output_ );
        }

        // The station as GET /v1/stations/st-7f3a shows it.
        //
        json station() const
        {
            const httplib::Result reply = server.send( "GET", "/v1/stations/" + station_id, "Bearer " + admin_token );
            if ( !reply || reply->status != 200 )
            {
                return json();
            }

            return json::parse( reply->body );
        }

        // True when the station is online and every connector available.
        //
        bool online_and_available() const
        {
            const json shown = station();
            if ( !shown.is_object() || shown["state"] != "online" )
            {
                return false;
            }
            for ( const json& connector : shown["connectors"] )
            {
                if ( connector["state"] != "available" )
                {
                    return false;
                }
            }

            return true;
        }

        // The output of the station so far.
        //
        std::string output() const
        {
            std::ifstream file( output_, std::ios::binary );
            return std::string( std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() );
        }

        // Looks at the condition every tenth of a second until it holds or
        // the time passes; gives whether it holds.
        //
        static bool wait_until( const std::chrono::milliseconds time, const std::function<bool()>& condition )
        {
            const auto end = std::chrono::steady_clock::now() + time;
            while ( !condition() )
            {
                if ( std::chrono::steady_clock::now() >= end )
                {
                    return false;
                }
                std::this_thread::sleep_for( std::chrono::milliseconds( 100 ) );
            }

            return true;
        }

        ev_charging::infrastructure::SystemClock clock;
        ev_charging::application::StationList stations{ clock };
        ev_charging::test_support::NoStationStarter no_starter{ stations };
        ev_charging::application::LanguageSettings languages{ std::vector<std::string>() };
        RunningServer server{
            ev_charging::composition::build_router(
                std::filesystem::path(),
                admin_token,
                {},
                stations,
                no_starter.starter,
                no_starter.stopper,
                languages ),
            ev_charging::composition::build_station_connections( stations ) };

    private:
        std::filesystem::path output_ =
            std::filesystem::temp_directory_path() / "evc-station-program-test" /
            ( std::string( testing::UnitTest::GetInstance()->current_test_info()->name() ) + ".log" );
    };

    // The program connects, boots and reports both connectors; within 10
    // seconds the service shows the station online with both connectors
    // available. Every frame is a line of its output, the token none, and
    // Ctrl+Break or SIGTERM ends it with code 0.
    //
    TEST_F( StationProgramTest, IsOnlineWithItsConnectorsAvailableWithinTenSeconds )
    {
        ASSERT_TRUE( server.bound() );
        const auto program = start_station();
        ASSERT_TRUE( program->running() );

        EXPECT_TRUE( wait_until(
            online_time,
            [this]
            {
                return online_and_available();
            } ) )
            << output();
        EXPECT_EQ( station()["connectors"].size(), 2u );

        const std::string text = output();
        EXPECT_NE(
            text.find( "st-7f3a -> service: [2,\"1\",\"BootNotification\",{\"chargePointModel\":\"ac-22-type2\"" ),
            std::string::npos )
            << text;
        EXPECT_NE( text.find( "service -> st-7f3a: [3,\"1\",{\"currentTime\":" ), std::string::npos ) << text;
        EXPECT_EQ( count_of( text, "\"StatusNotification\",{\"connectorId\":" ), 2u ) << text;
        EXPECT_EQ( text.find( station_token ), std::string::npos );

        EXPECT_EQ( program->stop( stop_time ), 0 ) << output();
    }

    // The service closes the connection of the program when another
    // connection of the station replaces it; the program connects again
    // and boots again, and is online once more.
    //
    TEST_F( StationProgramTest, ConnectsAgainWhenTheConnectionIsLost )
    {
        ASSERT_TRUE( server.bound() );
        const auto program = start_station();
        ASSERT_TRUE( program->running() );
        ASSERT_TRUE( wait_until(
            online_time,
            [this]
            {
                return online_and_available();
            } ) )
            << output();

        {
            httplib::ws::WebSocketClient other(
                server.station_url( station_id ), httplib::Headers{ { "Sec-WebSocket-Protocol", "ocpp1.6" } } );
            other.set_basic_auth( station_id, station_token );
            ASSERT_TRUE( other.connect() );
        }

        EXPECT_TRUE( wait_until(
            std::chrono::seconds( 15 ),
            [this]
            {
                return count_of( output(), "\"BootNotification\"" ) >= 2;
            } ) )
            << output();
        EXPECT_TRUE( wait_until(
            online_time,
            [this]
            {
                return online_and_available();
            } ) )
            << output();

        EXPECT_EQ( program->stop( stop_time ), 0 ) << output();
    }

    // A service that closes the connection with code 1000, as the service
    // does when it stops the station, ends the program: it does not
    // connect again, and ends with code 0 by itself. A bare WebSocket
    // server stands for the service here; it closes the connection on the
    // first message of the station.
    //
    TEST_F( StationProgramTest, EndsWhenTheServiceClosesTheConnectionWithCode1000 )
    {
        httplib::Server closing_service;
        closing_service.WebSocket(
            "/stations/:id/connection",
            []( const httplib::Request&, httplib::ws::WebSocket& socket )
            {
                std::string message;
                socket.read( message );
                socket.close( httplib::ws::CloseStatus::Normal, "the station is stopped" );
            },
            []( const std::vector<std::string>& )
            {
                return std::string( "ocpp1.6" );
            } );
        const int port = closing_service.bind_to_any_port( "127.0.0.1" );
        ASSERT_GT( port, 0 );
        std::thread listener(
            [&closing_service]
            {
                closing_service.listen_after_bind();
            } );

        const auto program =
            start_station_at( "ws://127.0.0.1:" + std::to_string( port ) + "/stations/" + station_id + "/connection" );
        EXPECT_TRUE( program->running() );

        EXPECT_EQ( program->wait( online_time ), 0 ) << output();
        EXPECT_NE( output().find( "code 1000" ), std::string::npos ) << output();
        EXPECT_EQ( count_of( output(), "connecting to" ), 1u ) << output();

        closing_service.stop();
        listener.join();
    }

    // After the boot the program sends a heartbeat every interval of the
    // answer, 10 seconds, and the service shows its time.
    //
    TEST_F( StationProgramTest, SendsAHeartbeatEveryInterval )
    {
        ASSERT_TRUE( server.bound() );
        const auto program = start_station();
        ASSERT_TRUE( program->running() );

        EXPECT_TRUE( wait_until(
            std::chrono::seconds( 15 ),
            [this]
            {
                return output().find( "\"Heartbeat\",{}]" ) != std::string::npos;
            } ) )
            << output();
        EXPECT_TRUE( wait_until(
            std::chrono::seconds( 2 ),
            [this]
            {
                return station()["last_heartbeat_at"].is_string();
            } ) );

        EXPECT_EQ( program->stop( stop_time ), 0 ) << output();
    }
}  // namespace
