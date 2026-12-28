// Tests the use case that stops a station, with a station runtime of the
// test that starts no program: the request makes the station "stopping"
// at once and returns, its token is no longer accepted, the runtime is
// asked to end the program on the thread of the stops, and only then the
// station leaves the list and frees its place under the limit.
//
//   test --> StationStopper::stop( "st-7f3a" ) --> "stopping"
//                    |  the thread of the stops
//                    v
//            HeldStationRuntime::stop   blocks until the test lets it go, or
//                    |                  fails as a program that cannot be ended
//                    v
//            the station leaves the list; the report gets it
//
// stop_program takes the same thread for a program alone: the list is
// left as it was, and the report gets only a failure.
//

#include "application/clock.h"
#include "application/station_list.h"
#include "application/station_runtime.h"
#include "application/stop_station.h"
#include "held_station_runtime.h"

#include <gtest/gtest.h>
#include <mutex>
#include <string>
#include <vector>

namespace
{
    using ev_charging::application::AddResult;
    using ev_charging::application::StationList;
    using ev_charging::application::StationStopped;
    using ev_charging::application::StationStopper;
    using ev_charging::application::StopOutcome;
    using ev_charging::application::StopResult;
    using ev_charging::application::TimePoint;
    using ev_charging::domain::StationState;
    using ev_charging::test_support::HeldStationRuntime;

    // A clock that stands still: no timeout of a station passes.
    //
    class StillClock final : public ev_charging::application::IClock
    {
    public:
        TimePoint now() const override
        {
            return TimePoint{};
        }
    };

    // The id of the station of the tests.
    //
    const std::string station_id = "st-7f3a";

    // A list that holds at most two stations, with the station of the
    // tests in it, and the use case with the runtime of the test.
    //
    class StopStationTest : public testing::Test
    {
    protected:
        StopStationTest()
        {
            EXPECT_EQ( stations.add( station_id, "station-01", "token-1", {} ), AddResult::added );
        }

        // A test that failed while it held the runtime lets it go, so the
        // end of the use case does not wait for ever.
        //
        ~StopStationTest() override
        {
            runtime.let_go();
        }

        // Every report the use case gave so far.
        //
        std::vector<StationStopped> reported()
        {
            const std::lock_guard<std::mutex> lock( reports_mutex );
            return reports;
        }

        StillClock clock;
        StationList stations{ clock, 2 };
        HeldStationRuntime runtime{ stations };
        std::mutex reports_mutex;
        std::vector<StationStopped> reports;
        StationStopper stopper{
            stations,
            runtime,
            [this]( const StationStopped& stopped )
            {
                const std::lock_guard<std::mutex> lock( reports_mutex );
                reports.push_back( stopped );
            } };
    };

    // The station is "stopping" at once and no longer has a token, the
    // runtime ends its program while it is still in the list, and then it
    // leaves the list.
    //
    TEST_F( StopStationTest, MakesTheStationStoppingThenTakesItOutOfTheList )
    {
        runtime.hold();

        const StopOutcome outcome = stopper.stop( station_id );

        EXPECT_EQ( outcome.result, StopResult::stopping );
        ASSERT_TRUE( outcome.change );
        EXPECT_EQ( outcome.change->station_id, station_id );
        EXPECT_EQ( outcome.change->from, StationState::starting );
        EXPECT_EQ( outcome.change->to, StationState::stopping );
        ASSERT_TRUE( stations.find( station_id ) );
        EXPECT_EQ( stations.find( station_id )->state, StationState::stopping );
        EXPECT_FALSE( stations.token_of( station_id ) );

        runtime.wait_for_stops( 1 );
        runtime.let_go();
        stopper.wait_until_done();

        ASSERT_EQ( runtime.stops().size(), 1u );
        EXPECT_EQ( runtime.stops()[0].station_id, station_id );
        EXPECT_EQ( runtime.stops()[0].state, StationState::stopping );
        EXPECT_FALSE( stations.find( station_id ) );
        ASSERT_EQ( reported().size(), 1u );
        EXPECT_EQ( reported()[0].station_id, station_id );
        EXPECT_EQ( reported()[0].failure, "" );
    }

    // A station that no station has is not found, and nothing is stopped.
    //
    TEST_F( StopStationTest, FindsNoUnknownStation )
    {
        const StopOutcome outcome = stopper.stop( "st-0000" );
        stopper.wait_until_done();

        EXPECT_EQ( outcome.result, StopResult::not_found );
        EXPECT_FALSE( outcome.change );
        EXPECT_TRUE( runtime.stops().empty() );
        EXPECT_EQ( stations.find( station_id )->state, StationState::starting );
    }

    // A second stop while the first one runs is busy, and the program is
    // ended once.
    //
    TEST_F( StopStationTest, RefusesASecondStopWhileTheStationIsStopping )
    {
        runtime.hold();
        EXPECT_EQ( stopper.stop( station_id ).result, StopResult::stopping );
        runtime.wait_for_stops( 1 );

        const StopOutcome second = stopper.stop( station_id );

        EXPECT_EQ( second.result, StopResult::busy );
        EXPECT_FALSE( second.change );
        runtime.let_go();
        stopper.wait_until_done();
        EXPECT_EQ( runtime.stops().size(), 1u );
        EXPECT_FALSE( stations.find( station_id ) );
    }

    // A program that cannot be ended still takes the station out of the
    // list, and the report says what failed.
    //
    TEST_F( StopStationTest, TakesTheStationOutOfTheListWhenTheRuntimeFails )
    {
        runtime.fail();

        EXPECT_EQ( stopper.stop( station_id ).result, StopResult::stopping );
        stopper.wait_until_done();

        EXPECT_FALSE( stations.find( station_id ) );
        ASSERT_EQ( reported().size(), 1u );
        EXPECT_EQ( reported()[0].failure, "the program of st-7f3a cannot be ended" );
    }

    // The place of a stopping station under the limit is free only once
    // the station has left the list.
    //
    TEST_F( StopStationTest, FreesThePlaceUnderTheLimitOnlyWhenTheStationLeaves )
    {
        EXPECT_EQ( stations.add( "st-0002", "station-02", "token-2", {} ), AddResult::added );
        runtime.hold();
        EXPECT_EQ( stopper.stop( station_id ).result, StopResult::stopping );
        runtime.wait_for_stops( 1 );

        EXPECT_EQ( stations.add( "st-0003", "station-03", "token-3", {} ), AddResult::limit_reached );

        runtime.let_go();
        stopper.wait_until_done();
        EXPECT_EQ( stations.add( "st-0003", "station-03", "token-3", {} ), AddResult::added );
    }

    // stop_all makes every station "stopping" but the one that is stopping
    // already, and every one of them leaves the list.
    //
    TEST_F( StopStationTest, StopsEveryStation )
    {
        EXPECT_EQ( stations.add( "st-0002", "station-02", "token-2", {} ), AddResult::added );
        runtime.hold();
        EXPECT_EQ( stopper.stop( station_id ).result, StopResult::stopping );

        const auto changes = stopper.stop_all();

        ASSERT_EQ( changes.size(), 1u );
        EXPECT_EQ( changes[0].station_id, "st-0002" );
        EXPECT_EQ( changes[0].to, StationState::stopping );
        runtime.let_go();
        stopper.wait_until_done();
        EXPECT_TRUE( stations.stations().empty() );
        EXPECT_EQ( runtime.stops().size(), 2u );
        EXPECT_EQ( reported().size(), 2u );
    }

    // stop_program ends the program on the thread of the stops and
    // returns before it has ended; the station stays in the list as it
    // was, and nothing is reported.
    //
    TEST_F( StopStationTest, EndsAProgramAloneWithoutChangingTheList )
    {
        runtime.hold();

        stopper.stop_program( station_id );
        runtime.wait_for_stops( 1 );
        EXPECT_EQ( stations.find( station_id )->state, StationState::starting );

        runtime.let_go();
        stopper.wait_until_done();
        ASSERT_EQ( runtime.stops().size(), 1u );
        EXPECT_EQ( runtime.stops()[0].station_id, station_id );
        ASSERT_TRUE( stations.find( station_id ) );
        EXPECT_EQ( stations.find( station_id )->state, StationState::starting );
        EXPECT_TRUE( reported().empty() );
    }

    // A program of stop_program that cannot be ended is reported, so the
    // log names what is left to clean up.
    //
    TEST_F( StopStationTest, ReportsAProgramAloneThatCannotBeEnded )
    {
        runtime.fail();

        stopper.stop_program( "st-0002" );
        stopper.wait_until_done();

        ASSERT_EQ( reported().size(), 1u );
        EXPECT_EQ( reported()[0].station_id, "st-0002" );
        EXPECT_EQ( reported()[0].failure, "the program of st-0002 cannot be ended" );
        EXPECT_TRUE( stations.find( station_id ) );
    }

    // The end of the use case finishes the stops asked for before.
    //
    TEST( StationStopper, FinishesTheStopsAskedForWhenItEnds )
    {
        StillClock clock;
        StationList stations{ clock };
        EXPECT_EQ( stations.add( station_id, "station-01", "token-1", {} ), AddResult::added );
        HeldStationRuntime runtime{ stations };
        {
            StationStopper stopper( stations, runtime, nullptr );
            EXPECT_EQ( stopper.stop( station_id ).result, StopResult::stopping );
        }

        EXPECT_EQ( runtime.stops().size(), 1u );
        EXPECT_FALSE( stations.find( station_id ) );
    }
}  // namespace
