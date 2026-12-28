// Tests the event log of a station: the log gives its events newest
// first and keeps only its last 200, and the list of stations writes an
// event at the start of a station, at each boot, at each change of the
// state of the station or of a connector, at a timeout and at a stop. The
// list takes the time from a clock of the test, which the test moves by
// hand, so each event has a time of its own and a timeout takes no time.
//

#include "application/clock.h"
#include "application/station_event_log.h"
#include "application/station_list.h"
#include "domain/station_log_event.h"

#include <chrono>
#include <gtest/gtest.h>
#include <string>
#include <vector>

namespace
{
    using ev_charging::application::AddResult;
    using ev_charging::application::events_per_station;
    using ev_charging::application::IClock;
    using ev_charging::application::StationEventLog;
    using ev_charging::application::StationList;
    using ev_charging::application::TimePoint;
    using ev_charging::domain::ConnectorState;
    using ev_charging::domain::ConnectorStateChanged;
    using ev_charging::domain::LogEventKind;
    using ev_charging::domain::StationBooted;
    using ev_charging::domain::StationHeartbeat;
    using ev_charging::domain::StationLogEvent;
    using ev_charging::domain::StationState;
    using namespace std::chrono_literals;

    // A clock that stands still until the test moves it.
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
        TimePoint now_ = TimePoint{} + 1000h;  // Any moment; the tests count from it
    };

    // An event of the station of the tests, the n-th one: its time is n
    // seconds after 1970-01-01T00:00:00Z, so the test tells the events
    // apart by their time.
    //
    StationLogEvent numbered_event( const int n )
    {
        StationLogEvent event;
        event.time = TimePoint{} + std::chrono::seconds( n );
        event.kind = LogEventKind::state_changed;
        event.station_id = "st-7f3a";
        event.from = StationState::offline;
        event.to = StationState::online;

        return event;
    }

    // The words of the kinds of the events, newest first.
    //
    std::vector<std::string> kinds_of( const std::vector<StationLogEvent>& events )
    {
        std::vector<std::string> kinds;
        for ( const StationLogEvent& event : events )
        {
            kinds.emplace_back( ev_charging::domain::log_event_kind_name( event.kind ) );
        }

        return kinds;
    }

    // The words of a state an event names, or "none".
    //
    std::string from_of( const StationLogEvent& event )
    {
        return event.from ? std::string( ev_charging::domain::logged_state_name( *event.from ) ) : "none";
    }

    std::string to_of( const StationLogEvent& event )
    {
        return std::string( ev_charging::domain::logged_state_name( event.to ) );
    }

    // A profile with two connectors.
    //
    ev_charging::domain::StationProfile two_connector_profile()
    {
        ev_charging::domain::StationProfile profile;
        profile.id = "dc-50-multi";
        profile.connectors = {
            { 1, ev_charging::domain::ConnectorType::ccs2, 50 },
            { 2, ev_charging::domain::ConnectorType::chademo, 50 } };

        return profile;
    }

    // The id and the token of the station of the tests.
    //
    const std::string station_id = "st-7f3a";
    const std::string station_token = "test-station-token";  // evc: not a secret

    // A list with the station of the tests in it.
    //
    class StationEventsTest : public testing::Test
    {
    protected:
        StationEventsTest()
        {
            EXPECT_EQ( list.add( station_id, "station-01", station_token, two_connector_profile() ), AddResult::added );
        }

        // The events of the station of the tests, newest first.
        //
        std::vector<StationLogEvent> events() const
        {
            return list.events_of( station_id ).value();
        }

        TestClock clock;
        StationList list{ clock };
    };

    // An empty log gives nothing; the events come back newest first.
    //
    TEST( StationEventLog, GivesTheEventsNewestFirst )
    {
        StationEventLog log;
        EXPECT_TRUE( log.newest_first().empty() );

        log.add( numbered_event( 1 ) );
        log.add( numbered_event( 2 ) );
        log.add( numbered_event( 3 ) );

        const std::vector<StationLogEvent> events = log.newest_first();
        ASSERT_EQ( events.size(), 3U );
        EXPECT_EQ( events[0].time, numbered_event( 3 ).time );
        EXPECT_EQ( events[1].time, numbered_event( 2 ).time );
        EXPECT_EQ( events[2].time, numbered_event( 1 ).time );
    }

    // A log keeps its last 200 events: the 201st pushes out the first, and
    // the newest stays at the front.
    //
    TEST( StationEventLog, KeepsTheLastTwoHundredEvents )
    {
        EXPECT_EQ( events_per_station, 200U );

        StationEventLog log;
        for ( int n = 1; n <= 200; ++n )
        {
            log.add( numbered_event( n ) );
        }
        EXPECT_EQ( log.newest_first().size(), 200U );
        EXPECT_EQ( log.newest_first().back().time, numbered_event( 1 ).time );

        log.add( numbered_event( 201 ) );
        const std::vector<StationLogEvent> events = log.newest_first();
        ASSERT_EQ( events.size(), 200U );
        EXPECT_EQ( events.front().time, numbered_event( 201 ).time );
        EXPECT_EQ( events.back().time, numbered_event( 2 ).time );
    }

    // A new station has one event: it was started, at the time it was
    // added, with no state before.
    //
    TEST_F( StationEventsTest, WritesTheStart )
    {
        const std::vector<StationLogEvent> written = events();
        ASSERT_EQ( written.size(), 1U );
        EXPECT_EQ( written[0].kind, LogEventKind::started );
        EXPECT_EQ( written[0].station_id, station_id );
        EXPECT_EQ( written[0].time, clock.now() );
        EXPECT_FALSE( written[0].connector_id );
        EXPECT_EQ( from_of( written[0] ), "none" );
        EXPECT_EQ( to_of( written[0] ), "starting" );
    }

    // A boot makes the station online, and a status of a connector that
    // changes its state is written with the connector; a heartbeat, a
    // status that changes nothing and connector 0 write nothing.
    //
    TEST_F( StationEventsTest, WritesTheBootAndEachChangeOfAConnector )
    {
        clock.advance( 1s );
        list.apply( station_id, StationBooted{ "Vendor", "Model", {}, {} } );
        clock.advance( 1s );
        list.apply( station_id, ConnectorStateChanged{ 1, ConnectorState::available } );
        list.apply( station_id, ConnectorStateChanged{ 1, ConnectorState::available } );
        list.apply( station_id, ConnectorStateChanged{ 0, ConnectorState::available } );
        list.apply( station_id, ConnectorStateChanged{ 3, ConnectorState::available } );
        list.apply( station_id, StationHeartbeat{} );

        const std::vector<StationLogEvent> written = events();
        EXPECT_EQ(
            kinds_of( written ), ( std::vector<std::string>{ "connector_changed", "boot_notification", "started" } ) );
        ASSERT_EQ( written.size(), 3U );

        EXPECT_EQ( written[0].time, clock.now() );
        EXPECT_EQ( written[0].connector_id, 1 );
        EXPECT_EQ( from_of( written[0] ), "unavailable" );
        EXPECT_EQ( to_of( written[0] ), "available" );

        EXPECT_EQ( written[1].time, clock.now() - 1s );
        EXPECT_FALSE( written[1].connector_id );
        EXPECT_EQ( from_of( written[1] ), "starting" );
        EXPECT_EQ( to_of( written[1] ), "online" );
    }

    // A silent online station goes offline with a lost heartbeat, and its
    // next message makes it online again.
    //
    TEST_F( StationEventsTest, WritesTheLostHeartbeatAndTheReturn )
    {
        list.apply( station_id, StationBooted{ "Vendor", "Model", {}, {} } );
        clock.advance( 30s );
        list.check_timeouts();
        clock.advance( 5s );
        list.apply( station_id, StationHeartbeat{} );

        const std::vector<StationLogEvent> written = events();
        EXPECT_EQ(
            kinds_of( written ),
            ( std::vector<std::string>{ "state_changed", "heartbeat_lost", "boot_notification", "started" } ) );
        ASSERT_EQ( written.size(), 4U );
        EXPECT_EQ( from_of( written[0] ), "offline" );
        EXPECT_EQ( to_of( written[0] ), "online" );
        EXPECT_EQ( written[1].time, clock.now() - 5s );
        EXPECT_EQ( from_of( written[1] ), "online" );
        EXPECT_EQ( to_of( written[1] ), "offline" );
    }

    // A station without a boot in time fails, and the boot that comes
    // late is written too, though it changes nothing.
    //
    TEST_F( StationEventsTest, WritesTheBootTimeoutAndARefusedBoot )
    {
        clock.advance( 30s );
        list.check_timeouts();
        list.apply( station_id, StationBooted{ "Vendor", "Model", {}, {} } );

        const std::vector<StationLogEvent> written = events();
        EXPECT_EQ(
            kinds_of( written ), ( std::vector<std::string>{ "boot_notification", "boot_timeout", "started" } ) );
        ASSERT_EQ( written.size(), 3U );
        EXPECT_EQ( from_of( written[0] ), "failed" );
        EXPECT_EQ( to_of( written[0] ), "failed" );
        EXPECT_EQ( from_of( written[1] ), "starting" );
        EXPECT_EQ( to_of( written[1] ), "failed" );
    }

    // A stop is written once, from the state the station was in; a second
    // request to stop it writes nothing.
    //
    TEST_F( StationEventsTest, WritesTheStop )
    {
        list.apply( station_id, StationBooted{ "Vendor", "Model", {}, {} } );
        clock.advance( 1s );
        list.begin_stop( station_id );
        list.begin_stop( station_id );
        list.begin_stop_all();

        const std::vector<StationLogEvent> written = events();
        EXPECT_EQ(
            kinds_of( written ), ( std::vector<std::string>{ "stop_requested", "boot_notification", "started" } ) );
        ASSERT_EQ( written.size(), 3U );
        EXPECT_EQ( written[0].time, clock.now() );
        EXPECT_EQ( from_of( written[0] ), "online" );
        EXPECT_EQ( to_of( written[0] ), "stopping" );
    }

    // Stopping every station at once, as the service does when it exits,
    // writes the stop of each.
    //
    TEST_F( StationEventsTest, WritesTheStopOfEveryStation )
    {
        list.begin_stop_all();

        const std::vector<StationLogEvent> written = events();
        EXPECT_EQ( kinds_of( written ), ( std::vector<std::string>{ "stop_requested", "started" } ) );
        ASSERT_EQ( written.size(), 2U );
        EXPECT_EQ( from_of( written[0] ), "starting" );
    }

    // No station with the id has no log; the log goes with its station.
    //
    TEST_F( StationEventsTest, HasNoLogWithoutTheStation )
    {
        EXPECT_FALSE( list.events_of( "st-0000" ) );

        EXPECT_TRUE( list.remove( station_id ) );
        EXPECT_FALSE( list.events_of( station_id ) );

        EXPECT_EQ( list.add( station_id, "station-01", "other", two_connector_profile() ), AddResult::added );
        EXPECT_EQ( events().size(), 1U );
    }
}  // namespace
