// Tests GET /v1/stations/{id}/events against a real server of the
// service: a station is put in its list directly, and the events that
// change it are given to the list as the connection of the station would
// give them. The list takes the time from a clock of the test, so the
// times of the events in the reply are known.
//
//   test --> list: add, boot, connector 1 available, 30 s of silence
//   test --> GET /v1/stations/st-7f3a/events --> 200, the newest first
//

#include "application/clock.h"
#include "application/language_settings.h"
#include "application/station_list.h"
#include "composition/service.h"
#include "running_server.h"

#include <chrono>
#include <filesystem>
#include <gtest/gtest.h>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <string>

namespace
{
    using ev_charging::application::IClock;
    using ev_charging::application::TimePoint;
    using ev_charging::test_support::RunningServer;
    using nlohmann::json;
    using namespace std::chrono_literals;

    // A clock that stands still until the test moves it; it starts at
    // 2026-12-20T10:20:30Z, 1797762030 s after 1970-01-01T00:00:00Z.
    //
    class TestClock final : public IClock
    {
    public:
        TimePoint now() const override
        {
            return now_;
        }

        // Moves the clock forward.
        //
        void advance( const std::chrono::seconds time )
        {
            now_ += time;
        }

    private:
        TimePoint now_ = TimePoint{} + std::chrono::seconds{ 1797762030 };
    };

    // The administrator token and the station of the tests.
    //
    const std::string admin_token = "test-admin-token";      // evc: not a secret
    const std::string station_token = "test-station-token";  // evc: not a secret
    const std::string station_id = "st-7f3a";

    // A profile with one connector.
    //
    ev_charging::domain::StationProfile one_connector_profile()
    {
        ev_charging::domain::StationProfile profile;
        profile.id = "ac-22-type2";
        profile.connectors = { { 1, ev_charging::domain::ConnectorType::type2, 22 } };

        return profile;
    }

    // The service with the station of the tests in its list, on a free
    // port.
    //
    class StationEventsRouteTest : public testing::Test
    {
    protected:
        StationEventsRouteTest()
        {
            EXPECT_EQ(
                stations.add( station_id, "station-01", station_token, one_connector_profile() ),
                ev_charging::application::AddResult::added );
        }

        // Sends GET with the administrator token and gives the body as
        // JSON; the status must be the one expected.
        //
        json get( const std::string& path, const int expected_status ) const
        {
            const httplib::Result reply = server.send( "GET", path, "Bearer " + admin_token );
            EXPECT_TRUE( reply ) << path;
            if ( !reply )
            {
                return json();
            }
            EXPECT_EQ( reply->status, expected_status ) << path << ": " << reply->body;

            return json::parse( reply->body );
        }

        TestClock clock;
        ev_charging::application::StationList stations{ clock };
        ev_charging::test_support::NoStationStarter no_starter{ stations };
        ev_charging::application::LanguageSettings languages{ std::vector<std::string>() };
        RunningServer server{ ev_charging::composition::build_router(
            std::filesystem::path(),
            admin_token,
            {},
            stations,
            no_starter.starter,
            no_starter.stopper,
            languages ) };
    };

    // The start, the boot, the connector and the lost heartbeat come back
    // newest first, each with its time in UTC to the second, its kind, its
    // connector and the states before and after.
    //
    TEST_F( StationEventsRouteTest, AnswersTheEventsNewestFirst )
    {
        ASSERT_TRUE( server.bound() );

        clock.advance( 1s );
        stations.apply( station_id, ev_charging::domain::StationBooted{ "Vendor", "Model", {}, {} } );
        clock.advance( 1s );
        stations.apply(
            station_id,
            ev_charging::domain::ConnectorStateChanged{ 1, ev_charging::domain::ConnectorState::available } );
        clock.advance( 30s );
        stations.check_timeouts();

        EXPECT_EQ( get( "/v1/stations/st-7f3a/events", 200 ), json::parse( R"({
            "station_id": "st-7f3a",
            "events": [
              { "time": "2026-12-20T10:21:02Z", "kind": "heartbeat_lost", "connector": null, "from": "online", "to": "offline" },
              { "time": "2026-12-20T10:20:32Z", "kind": "connector_changed", "connector": 1, "from": "unavailable", "to": "available" },
              { "time": "2026-12-20T10:20:31Z", "kind": "boot_notification", "connector": null, "from": "starting", "to": "online" },
              { "time": "2026-12-20T10:20:30Z", "kind": "started", "connector": null, "from": null, "to": "starting" }
            ]
          })" ) );

        // The station itself is still at its own path.
        EXPECT_EQ( get( "/v1/stations/st-7f3a", 200 )["state"], "offline" );
    }

    // An unknown station is 404 station_not_found, also once a station
    // has left the list; without the administrator token the route
    // answers 401.
    //
    TEST_F( StationEventsRouteTest, AnswersAnUnknownStationWith404AndNeedsTheToken )
    {
        ASSERT_TRUE( server.bound() );

        EXPECT_EQ(
            get( "/v1/stations/st-0000/events", 404 ),
            json::parse( R"({"error":{"code":"station_not_found","message":"No station with id st-0000."}})" ) );

        const httplib::Result without_token = server.send( "GET", "/v1/stations/st-7f3a/events" );
        ASSERT_TRUE( without_token );
        EXPECT_EQ( without_token->status, 401 );

        EXPECT_TRUE( stations.remove( station_id ) );
        EXPECT_EQ( get( "/v1/stations/st-7f3a/events", 404 )["error"]["code"], "station_not_found" );
    }
}  // namespace
