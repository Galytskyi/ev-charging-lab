// Tests the list of stations: a new station is starting with the
// connectors of its profile, its events change its state, its connectors
// and its last heartbeat, and its timeouts make it failed or offline; a
// list with a limit takes no station past it, also from many threads at
// once. The
// list takes the time from a clock of the test, which the test moves by
// hand, so a timeout of 30 s takes no time.
//

#include "application/clock.h"
#include "application/station_list.h"

#include <atomic>
#include <chrono>
#include <gtest/gtest.h>
#include <string>
#include <thread>
#include <vector>

namespace
{
    using ev_charging::application::AddResult;
    using ev_charging::application::IClock;
    using ev_charging::application::Station;
    using ev_charging::application::StationList;
    using ev_charging::application::TimePoint;
    using ev_charging::domain::ConnectorState;
    using ev_charging::domain::ConnectorStateChanged;
    using ev_charging::domain::StationBooted;
    using ev_charging::domain::StationHeartbeat;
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
    class StationListTest : public testing::Test
    {
    protected:
        StationListTest()
        {
            EXPECT_EQ( list.add( station_id, "station-01", station_token, two_connector_profile() ), AddResult::added );
        }

        // The station of the tests as the list shows it now.
        //
        Station station() const
        {
            return list.find( station_id ).value();
        }

        TestClock clock;
        StationList list{ clock };
    };

    // A new station is starting, at the time of the clock, with the
    // connectors of its profile unavailable and no heartbeat yet.
    //
    TEST_F( StationListTest, AddsAStartingStationWithTheConnectorsOfItsProfile )
    {
        const Station added = station();
        EXPECT_EQ( added.name, "station-01" );
        EXPECT_EQ( added.profile_id, "dc-50-multi" );
        EXPECT_EQ( added.state, StationState::starting );
        EXPECT_EQ( added.created_at, clock.now() );
        EXPECT_FALSE( added.last_heartbeat_at );
        ASSERT_EQ( added.connectors.size(), 2U );
        EXPECT_EQ( added.connectors[1].id, 2 );
        EXPECT_EQ( added.connectors[1].type, ev_charging::domain::ConnectorType::chademo );
        EXPECT_EQ( added.connectors[1].state, ConnectorState::unavailable );
        EXPECT_EQ( list.token_of( station_id ), station_token );
    }

    // An id is used once; an unknown id finds nothing.
    //
    TEST_F( StationListTest, RefusesAnIdThatIsTaken )
    {
        EXPECT_EQ( list.add( station_id, "station-02", "other", two_connector_profile() ), AddResult::id_taken );
        EXPECT_EQ( list.stations().size(), 1U );
        EXPECT_FALSE( list.find( "st-0000" ) );
        EXPECT_FALSE( list.token_of( "st-0000" ) );
        EXPECT_FALSE( list.apply( "st-0000", StationHeartbeat{} ) );
    }

    // A name is used once too, whatever the id.
    //
    TEST_F( StationListTest, RefusesANameThatIsTaken )
    {
        EXPECT_EQ( list.add( "st-0001", "station-01", "other", two_connector_profile() ), AddResult::name_taken );
        EXPECT_EQ( list.stations().size(), 1U );
        EXPECT_FALSE( list.find( "st-0001" ) );
    }

    // A list of two stations takes no third one, whatever its state; a
    // place is free again once a station leaves the list. A taken name is
    // still a taken name in a full list.
    //
    TEST( StationList, TakesNoStationPastItsLimit )
    {
        TestClock clock;
        StationList list{ clock, 2 };
        ASSERT_EQ( list.add( "st-0001", "station-01", "a", two_connector_profile() ), AddResult::added );
        ASSERT_EQ( list.add( "st-0002", "station-02", "b", two_connector_profile() ), AddResult::added );
        clock.advance( 31s );
        list.check_timeouts();

        EXPECT_EQ( list.add( "st-0003", "station-03", "c", two_connector_profile() ), AddResult::limit_reached );
        EXPECT_EQ( list.add( "st-0003", "station-01", "c", two_connector_profile() ), AddResult::name_taken );
        EXPECT_EQ( list.stations().size(), 2U );

        EXPECT_TRUE( list.remove( "st-0001" ) );
        EXPECT_EQ( list.add( "st-0003", "station-03", "c", two_connector_profile() ), AddResult::added );
    }

    // Many threads that add stations at once to a list with three free
    // places get exactly three of them: the check of the limit and the
    // add are one step.
    //
    TEST( StationList, GivesTheLastPlacesToOneRequestEach )
    {
        constexpr int threads = 16;
        TestClock clock;
        StationList list{ clock, 3 };
        std::atomic<int> added{ 0 };

        std::vector<std::thread> workers;
        for ( int index = 0; index < threads; ++index )
        {
            workers.emplace_back(
                [&list, &added, index]()
                {
                    const std::string number = std::to_string( 1000 + index );
                    if ( list.add( "st-" + number, "station-" + number, "t", two_connector_profile() ) ==
                         AddResult::added )
                    {
                        ++added;
                    }
                } );
        }
        for ( std::thread& worker : workers )
        {
            worker.join();
        }

        EXPECT_EQ( added.load(), 3 );
        EXPECT_EQ( list.stations().size(), 3U );
    }

    // A removed station is gone with its token, and its name is free
    // again; an unknown id removes nothing.
    //
    TEST_F( StationListTest, RemovesAStation )
    {
        EXPECT_TRUE( list.remove( station_id ) );
        EXPECT_FALSE( list.find( station_id ) );
        EXPECT_FALSE( list.token_of( station_id ) );
        EXPECT_FALSE( list.remove( station_id ) );
        EXPECT_EQ( list.add( "st-0001", "station-01", "other", two_connector_profile() ), AddResult::added );
    }

    // A boot is accepted and makes the station online; a status sets the
    // state of its connector; a heartbeat sets the last heartbeat.
    //
    TEST_F( StationListTest, AppliesBootStatusAndHeartbeat )
    {
        const auto boot = list.apply( station_id, StationBooted{ "Vendor", "Model", {}, {} } );
        ASSERT_TRUE( boot );
        EXPECT_TRUE( boot->boot_accepted );
        ASSERT_TRUE( boot->change );
        EXPECT_EQ( boot->change->from, StationState::starting );
        EXPECT_EQ( boot->change->to, StationState::online );

        const auto status = list.apply( station_id, ConnectorStateChanged{ 1, ConnectorState::available } );
        ASSERT_TRUE( status );
        EXPECT_FALSE( status->unknown_connector );
        EXPECT_FALSE( status->change );

        clock.advance( 10s );
        const auto heartbeat = list.apply( station_id, StationHeartbeat{} );
        ASSERT_TRUE( heartbeat );
        EXPECT_EQ( heartbeat->time, clock.now() );

        const Station online = station();
        EXPECT_EQ( online.state, StationState::online );
        EXPECT_EQ( online.connectors[0].state, ConnectorState::available );
        EXPECT_EQ( online.connectors[1].state, ConnectorState::unavailable );
        EXPECT_EQ( online.last_heartbeat_at, clock.now() );
    }

    // Connector 0 is the whole station and changes no connector; a
    // connector the profile does not have is told back.
    //
    TEST_F( StationListTest, TellsAConnectorThatIsNotInTheProfile )
    {
        const auto whole_station = list.apply( station_id, ConnectorStateChanged{ 0, ConnectorState::faulted } );
        ASSERT_TRUE( whole_station );
        EXPECT_FALSE( whole_station->unknown_connector );

        const auto unknown = list.apply( station_id, ConnectorStateChanged{ 3, ConnectorState::faulted } );
        ASSERT_TRUE( unknown );
        EXPECT_TRUE( unknown->unknown_connector );

        for ( const auto& connector : station().connectors )
        {
            EXPECT_EQ( connector.state, ConnectorState::unavailable );
        }
    }

    // Without a boot the station is failed 30 s after it was added, a
    // heartbeat in between does not save it, and its boot is refused from
    // then on.
    //
    TEST_F( StationListTest, NoBootWithinThirtySecondsMakesItFailed )
    {
        clock.advance( 20s );
        list.apply( station_id, StationHeartbeat{} );
        clock.advance( 9s );
        EXPECT_TRUE( list.check_timeouts().empty() );
        EXPECT_EQ( station().state, StationState::starting );

        clock.advance( 1s );
        const auto changes = list.check_timeouts();
        ASSERT_EQ( changes.size(), 1U );
        EXPECT_EQ( changes[0].station_id, station_id );
        EXPECT_EQ( changes[0].to, StationState::failed );

        const auto late_boot = list.apply( station_id, StationBooted{ "Vendor", "Model", {}, {} } );
        ASSERT_TRUE( late_boot );
        EXPECT_FALSE( late_boot->boot_accepted );
        EXPECT_EQ( station().state, StationState::failed );
    }

    // An online station is offline after 3 x 10 s without a message, and
    // online again with its next message; the closed connection alone does
    // not count, only the silence.
    //
    TEST_F( StationListTest, SilenceOfThreeIntervalsMakesItOffline )
    {
        list.apply( station_id, StationBooted{ "Vendor", "Model", {}, {} } );
        clock.advance( 25s );
        list.apply( station_id, StationHeartbeat{} );
        clock.advance( 29s );
        EXPECT_TRUE( list.check_timeouts().empty() );

        clock.advance( 1s );
        const auto changes = list.check_timeouts();
        ASSERT_EQ( changes.size(), 1U );
        EXPECT_EQ( changes[0].from, StationState::online );
        EXPECT_EQ( changes[0].to, StationState::offline );
        EXPECT_TRUE( list.check_timeouts().empty() );

        const auto back = list.apply( station_id, ConnectorStateChanged{ 1, ConnectorState::available } );
        ASSERT_TRUE( back && back->change );
        EXPECT_EQ( back->change->to, StationState::online );
        EXPECT_EQ( station().state, StationState::online );
    }
}  // namespace
