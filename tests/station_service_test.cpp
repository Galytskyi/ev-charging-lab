// Tests the stations of the service from end to end: a server with the
// routes and the station connections of the service listens on a free
// port, a station is put in its list directly, and a WebSocket client
// speaks OCPP 1.6J as the station would. GET /v1/stations and
// GET /v1/stations/{id} then show what the station said.
//

#include "application/language_settings.h"
#include "application/station_list.h"
#include "composition/service.h"
#include "infrastructure/system_clock.h"
#include "running_server.h"

#include <chrono>
#include <filesystem>
#include <gtest/gtest.h>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <regex>
#include <string>

namespace
{
    using ev_charging::test_support::RunningServer;
    using nlohmann::json;

    // The administrator token and the station of the tests.
    //
    const std::string admin_token = "test-admin-token";      // evc: not a secret
    const std::string station_token = "test-station-token";  // evc: not a secret
    const std::string station_id = "st-7f3a";

    // A time of the API: "2026-12-20T10:20:30Z".
    //
    const std::regex utc_time_pattern( "[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z" );

    // The profile ac-22-type2: one connector of the type type2.
    //
    ev_charging::domain::StationProfile ac_22_profile()
    {
        ev_charging::domain::StationProfile profile;
        profile.id = "ac-22-type2";
        profile.title = "AC 22 kW";
        profile.max_station_power_kw = 22;
        profile.connectors = { { 1, ev_charging::domain::ConnectorType::type2, 22 } };

        return profile;
    }

    // The service with the station of the tests in its list, on a free
    // port.
    //
    class StationServiceTest : public testing::Test
    {
    protected:
        StationServiceTest()
        {
            EXPECT_EQ(
                stations.add( station_id, "station-01", station_token, ac_22_profile() ),
                ev_charging::application::AddResult::added );
        }

        // Sends GET with the administrator token and gives the body as
        // JSON; the status must be the one expected.
        //
        json get( const std::string& path, const int expected_status = 200 ) const
        {
            const httplib::Result reply = server.send( "GET", path, "Bearer " + admin_token );
            EXPECT_TRUE( reply ) << path;
            if ( !reply )
            {
                return json();
            }
            EXPECT_EQ( reply->status, expected_status ) << path;
            EXPECT_EQ( reply->get_header_value( "Content-Type" ), "application/json; charset=utf-8" );

            return json::parse( reply->body );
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
    };

    // A station that has not connected is starting, with its connector
    // unavailable, no heartbeat, no location and no session.
    //
    TEST_F( StationServiceTest, ListsANewStationAsStarting )
    {
        ASSERT_TRUE( server.bound() );

        const json expected = json::parse( R"({"stations":[{"id":"st-7f3a","name":"station-01",
            "profile":"ac-22-type2","location":null,"state":"starting","last_heartbeat_at":null,
            "connectors":[{"id":1,"type":"type2","state":"unavailable","session":null}]}]})" );
        EXPECT_EQ( get( "/v1/stations" ), expected );
        EXPECT_EQ( get( "/v1/stations/st-7f3a" ), expected["stations"][0] );
    }

    // An unknown id answers 404 station_not_found; the routes need the
    // administrator token.
    //
    TEST_F( StationServiceTest, AnswersAnUnknownStationWith404 )
    {
        ASSERT_TRUE( server.bound() );

        EXPECT_EQ(
            get( "/v1/stations/st-0000", 404 ),
            json::parse( R"({"error":{"code":"station_not_found","message":"No station with id st-0000."}})" ) );

        const httplib::Result without_token = server.send( "GET", "/v1/stations" );
        ASSERT_TRUE( without_token );
        EXPECT_EQ( without_token->status, 401 );
    }

    // The station connects with its token and the subprotocol ocpp1.6,
    // boots, reports its connector Available and sends a heartbeat; the
    // service answers each frame, and the list shows the station online
    // with its connector available and the time of its heartbeat.
    //
    TEST_F( StationServiceTest, ShowsAStationOnlineAndAvailableAfterItsMessages )
    {
        ASSERT_TRUE( server.bound() );

        httplib::ws::WebSocketClient station(
            server.station_url( station_id ), httplib::Headers{ { "Sec-WebSocket-Protocol", "ocpp1.6" } } );
        station.set_basic_auth( station_id, station_token );
        station.set_read_timeout( std::chrono::seconds{ 5 } );
        ASSERT_TRUE( station.connect() );
        EXPECT_EQ( station.subprotocol(), "ocpp1.6" );

        // Sends a frame and gives the answer of the service as JSON.
        const auto call = [&station]( const std::string& frame )
        {
            EXPECT_TRUE( station.send( frame ) );
            std::string answer;
            EXPECT_EQ( station.read( answer ), httplib::ws::Text ) << frame;

            return json::parse( answer );
        };

        const json boot = call(
            R"([2,"1","BootNotification",{"chargePointVendor":"EV Charging Lab","chargePointModel":"ac-22-type2"}])" );
        EXPECT_EQ( boot[0], 3 );
        EXPECT_EQ( boot[1], "1" );
        EXPECT_EQ( boot[2]["status"], "Accepted" );
        EXPECT_EQ( boot[2]["interval"], 10 );

        const json status =
            call( R"([2,"2","StatusNotification",{"connectorId":1,"errorCode":"NoError","status":"Available"}])" );
        EXPECT_EQ( status, json::parse( R"([3,"2",{}])" ) );

        const json heartbeat = call( R"([2,"3","Heartbeat",{}])" );
        EXPECT_EQ( heartbeat[1], "3" );
        EXPECT_TRUE( heartbeat[2].contains( "currentTime" ) );

        const json listed = get( "/v1/stations" )["stations"][0];
        EXPECT_EQ( listed["state"], "online" );
        EXPECT_EQ( listed["connectors"][0]["state"], "available" );
        EXPECT_TRUE( std::regex_match( listed["last_heartbeat_at"].get<std::string>(), utc_time_pattern ) );
        EXPECT_EQ( get( "/v1/stations/st-7f3a" ), listed );
    }

    // A wrong token and another subprotocol get no connection, and the
    // station stays starting.
    //
    TEST_F( StationServiceTest, DoesNotConnectAStationWithAWrongTokenOrSubprotocol )
    {
        ASSERT_TRUE( server.bound() );

        httplib::ws::WebSocketClient wrong_token(
            server.station_url( station_id ), httplib::Headers{ { "Sec-WebSocket-Protocol", "ocpp1.6" } } );
        wrong_token.set_basic_auth( station_id, "wrong" );
        const httplib::ws::Result refused = wrong_token.connect();
        EXPECT_FALSE( refused );
        EXPECT_EQ( refused.status(), 401 );

        httplib::ws::WebSocketClient other_protocol(
            server.station_url( station_id ), httplib::Headers{ { "Sec-WebSocket-Protocol", "ocpp2.0.1" } } );
        other_protocol.set_basic_auth( station_id, station_token );
        const httplib::ws::Result protocol_refused = other_protocol.connect();
        EXPECT_FALSE( protocol_refused );
        EXPECT_EQ( protocol_refused.status(), 400 );

        EXPECT_EQ( get( "/v1/stations/st-7f3a" )["state"], "starting" );
    }
}  // namespace
