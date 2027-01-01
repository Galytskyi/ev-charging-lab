// Tests the use case that starts a station, with a runtime of the test that
// starts no program and a source of random bytes of the test, so the ids
// and the tokens are known in advance: a good request puts a "starting"
// station with its place in the list and asks the runtime to start it; a
// wrong name, a wrong place, an unknown profile, a profile of OCPP 2.0.1
// and a name that is taken are refused before the runtime is asked; a
// runtime that fails leaves the list as it was. A stop that comes while
// the program starts leaves no program running, and the request does not
// wait for the program to end.
//

#include "application/clock.h"
#include "application/random_source.h"
#include "application/start_station.h"
#include "application/station_list.h"
#include "application/station_runtime.h"
#include "application/stop_station.h"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <gtest/gtest.h>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace
{
    using ev_charging::application::IClock;
    using ev_charging::application::IRandomSource;
    using ev_charging::application::IStationRuntime;
    using ev_charging::application::StartOutcome;
    using ev_charging::application::StartResult;
    using ev_charging::application::StationList;
    using ev_charging::application::StationRuntimeError;
    using ev_charging::application::StationStarter;
    using ev_charging::application::StationStopper;
    using ev_charging::application::StationToStart;
    using ev_charging::application::TimePoint;
    using ev_charging::domain::LocationProblem;
    using ev_charging::domain::Protocol;
    using ev_charging::domain::StationLocation;
    using ev_charging::domain::StationState;

    // A clock that always tells the same time.
    //
    class StillClock final : public IClock
    {
    public:
        TimePoint now() const override
        {
            return TimePoint{} + std::chrono::hours( 1000 );
        }
    };

    // Random bytes chosen by the test: the bytes of each call are taken
    // from the front of a queue; when it is empty, every byte is 0xab.
    //
    class TestRandom final : public IRandomSource
    {
    public:
        std::vector<std::uint8_t> bytes( const std::size_t count ) override
        {
            std::vector<std::uint8_t> bytes( count, 0xab );
            if ( !next.empty() )
            {
                bytes = next.front();
                next.pop_front();
            }

            return bytes;
        }

        std::deque<std::vector<std::uint8_t>> next;  // The bytes of the next calls, in order
    };

    // A runtime that starts nothing: it keeps what it was asked to start,
    // and fails when the test says so. while_starting, when the test sets
    // it, runs inside start, as what happens while a program starts.
    //
    class TestRuntime final : public IStationRuntime
    {
    public:
        void start( const StationToStart& station ) override
        {
            if ( fails )
            {
                throw StationRuntimeError( "the program ev-charging-station.exe was not found" );
            }

            if ( while_starting )
            {
                while_starting( station );
            }
            started.push_back( station );
        }

        void stop( const std::string_view station_id ) override
        {
            stopped.emplace_back( station_id );
        }

        bool fails = false;                   // True to fail every start
        std::vector<StationToStart> started;  // The stations it was asked to start
        std::vector<std::string> stopped;     // The ids it was asked to stop
        std::function<void( const StationToStart& station )> while_starting;
    };

    // A runtime that keeps the ids of the programs that run, as a real
    // one does: a program runs from the end of start until stop, and a
    // stop of a program that does not run does nothing. while_starting
    // runs inside start before the program is there. A stop that the test
    // holds returns only once the test lets it go, as the stop of a
    // program that takes its time to end. It may be called from several
    // threads at once.
    //
    class RunningProgramsRuntime final : public IStationRuntime
    {
    public:
        void start( const StationToStart& station ) override
        {
            if ( while_starting )
            {
                while_starting( station );
            }
            const std::lock_guard<std::mutex> lock( mutex_ );
            running_.insert( station.id );
        }

        void stop( const std::string_view station_id ) override
        {
            std::unique_lock<std::mutex> lock( mutex_ );
            running_.erase( std::string( station_id ) );
            ++stops_;
            changed_.notify_all();
            changed_.wait(
                lock,
                [this]
                {
                    return !held_;
                } );
        }

        // Makes every stop wait, once it has ended its program, until
        // let_go.
        //
        void hold()
        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            held_ = true;
        }

        // Lets every stop that waits, and every later one, go on.
        //
        void let_go()
        {
            {
                const std::lock_guard<std::mutex> lock( mutex_ );
                held_ = false;
            }
            changed_.notify_all();
        }

        // Waits until stop has been called the given number of times.
        //
        void wait_for_stops( const int count )
        {
            std::unique_lock<std::mutex> lock( mutex_ );
            changed_.wait(
                lock,
                [this, count]
                {
                    return stops_ >= count;
                } );
        }

        // The ids of the programs that run now.
        //
        std::set<std::string> running()
        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            return running_;
        }

        std::function<void( const StationToStart& station )> while_starting;

    private:
        std::mutex mutex_;
        std::condition_variable changed_;
        std::set<std::string> running_;
        bool held_ = false;
        int stops_ = 0;
    };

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

    // The place of the stations of the tests, with an address in
    // Ukrainian and an emoji.
    //
    const StationLocation kyiv{ 50.4501, 30.5234, "вул. Хрещатик, 1, Київ 🔌" };

    // A profile with one connector and the protocol given.
    //
    ev_charging::domain::StationProfile profile( const std::string& id, const Protocol protocol )
    {
        ev_charging::domain::StationProfile profile;
        profile.id = id;
        profile.protocol = protocol;
        profile.connectors = { { 1, ev_charging::domain::ConnectorType::type2, 22 } };

        return profile;
    }

    // The use case with a list, a runtime and random bytes of the test, and
    // two profiles: ac-22-type2 of OCPP 1.6J and dc-150-ccs2 of OCPP 2.0.1.
    //
    class StartStationTest : public ::testing::Test
    {
    protected:
        StillClock clock;
        StationList stations{ clock };
        TestRuntime runtime;
        TestRandom random;
        std::vector<std::string> stopped_later;  // The ids handed to the stop of a program alone
        StationStarter starter{
            stations,
            { profile( "ac-22-type2", Protocol::ocpp_1_6 ), profile( "dc-150-ccs2", Protocol::ocpp_2_0_1 ) },
            runtime,
            random,
            [this]( const std::string& station_id )
            {
                stopped_later.push_back( station_id );
            } };
    };

    // A good request: the token is 32 random bytes as 64 hexadecimal
    // digits, the id "st-" and 2 random bytes; the station is in the list,
    // starting, and the runtime got its id, name, token and profile.
    //
    TEST_F( StartStationTest, StartsAStationWithANewIdAndToken )
    {
        random.next = { std::vector<std::uint8_t>( 32, 0x5c ), { 0x7f, 0x3a } };

        const StartOutcome outcome = starter.start( "station-01", "ac-22-type2", kyiv );

        ASSERT_EQ( outcome.result, StartResult::started );
        ASSERT_TRUE( outcome.station );
        EXPECT_EQ( outcome.station->id, "st-7f3a" );
        EXPECT_EQ( outcome.station->name, "station-01" );
        EXPECT_EQ( outcome.station->profile_id, "ac-22-type2" );
        EXPECT_EQ( outcome.station->state, StationState::starting );
        ASSERT_TRUE( outcome.station->location );
        EXPECT_EQ( outcome.station->location->latitude, 50.4501 );
        EXPECT_EQ( outcome.station->location->longitude, 30.5234 );
        EXPECT_EQ( outcome.station->location->address, "вул. Хрещатик, 1, Київ 🔌" );
        EXPECT_EQ( stations.find( "st-7f3a" )->location->address, kyiv.address );
        ASSERT_EQ( runtime.started.size(), 1U );
        EXPECT_EQ( runtime.started[0].id, "st-7f3a" );
        EXPECT_EQ( runtime.started[0].name, "station-01" );
        EXPECT_EQ( runtime.started[0].token, repeated( "5c", 32 ) );
        EXPECT_EQ( runtime.started[0].profile.id, "ac-22-type2" );
        EXPECT_EQ( stations.token_of( "st-7f3a" ), repeated( "5c", 32 ) );
        EXPECT_EQ( stations.stations().size(), 1U );
        EXPECT_TRUE( stopped_later.empty() );
        EXPECT_TRUE( runtime.stopped.empty() );
    }

    // An id that another station has is not taken again: the next random
    // id is.
    //
    TEST_F( StartStationTest, TakesAnotherIdWhenTheRandomOneIsTaken )
    {
        random.next = { std::vector<std::uint8_t>( 32, 0x01 ), { 0x7f, 0x3a } };
        ASSERT_EQ( starter.start( "station-01", "ac-22-type2", kyiv ).result, StartResult::started );

        random.next = { std::vector<std::uint8_t>( 32, 0x02 ), { 0x7f, 0x3a }, { 0x00, 0x01 } };
        const StartOutcome outcome = starter.start( "station-02", "ac-22-type2", kyiv );

        ASSERT_EQ( outcome.result, StartResult::started );
        EXPECT_EQ( outcome.station->id, "st-0001" );
    }

    // A name of 1 to 32 Latin letters, digits and "-" is taken; an empty
    // one, a longer one, a space, "_" and a letter outside ASCII are not.
    //
    TEST( StationName, TakesLatinLettersDigitsAndHyphensUpTo32Characters )
    {
        using ev_charging::application::is_valid_station_name;

        EXPECT_TRUE( is_valid_station_name( "a" ) );
        EXPECT_TRUE( is_valid_station_name( "Station-01" ) );
        EXPECT_TRUE( is_valid_station_name( std::string( 32, 'x' ) ) );
        EXPECT_FALSE( is_valid_station_name( "" ) );
        EXPECT_FALSE( is_valid_station_name( std::string( 33, 'x' ) ) );
        EXPECT_FALSE( is_valid_station_name( "station 01" ) );
        EXPECT_FALSE( is_valid_station_name( "station_01" ) );
        EXPECT_FALSE( is_valid_station_name( "станція" ) );
        EXPECT_FALSE( is_valid_station_name( "station🔌" ) );
    }

    // Each refusal comes before the runtime is asked, and leaves the list
    // as it was.
    //
    TEST_F( StartStationTest, RefusesAWrongNameAnUnknownProfileAndOcpp201 )
    {
        EXPECT_EQ( starter.start( "station 01", "ac-22-type2", kyiv ).result, StartResult::invalid_name );
        EXPECT_EQ( starter.start( "station-01", "ac-99-none", kyiv ).result, StartResult::profile_not_found );
        EXPECT_EQ( starter.start( "station-01", "dc-150-ccs2", kyiv ).result, StartResult::protocol_not_supported );
        EXPECT_TRUE( runtime.started.empty() );
        EXPECT_TRUE( stations.stations().empty() );
    }

    // A place that breaks a rule is refused with the rule, after the name
    // and before the profile, and nothing is started.
    //
    TEST_F( StartStationTest, RefusesAWrongPlaceWithItsRule )
    {
        const StartOutcome latitude = starter.start( "station-01", "ac-99-none", { 91.0, 30.0, std::nullopt } );
        EXPECT_EQ( latitude.result, StartResult::invalid_location );
        EXPECT_EQ( latitude.location_problem, LocationProblem::latitude_out_of_range );

        const StationLocation long_address{ 50.0, 30.0, std::string( 201, 'a' ) };
        EXPECT_EQ(
            starter.start( "station-01", "ac-22-type2", long_address ).location_problem,
            LocationProblem::address_too_long );
        EXPECT_EQ( starter.start( "station 01", "ac-22-type2", long_address ).result, StartResult::invalid_name );
        EXPECT_TRUE( runtime.started.empty() );
        EXPECT_TRUE( stations.stations().empty() );
    }

    // A list that is full refuses the next station before its program is
    // asked to start.
    //
    TEST_F( StartStationTest, RefusesAStationPastTheLimit )
    {
        StationList full_list{ clock, 1 };
        StationStarter limited{
            full_list,
            { profile( "ac-22-type2", Protocol::ocpp_1_6 ) },
            runtime,
            random,
            [this]( const std::string& station_id )
            {
                stopped_later.push_back( station_id );
            } };
        ASSERT_EQ( limited.start( "station-01", "ac-22-type2", kyiv ).result, StartResult::started );

        random.next = { std::vector<std::uint8_t>( 32, 0x02 ), { 0x00, 0x02 } };
        const StartOutcome outcome = limited.start( "station-02", "ac-22-type2", kyiv );

        EXPECT_EQ( outcome.result, StartResult::limit_reached );
        EXPECT_FALSE( outcome.station );
        EXPECT_EQ( runtime.started.size(), 1U );
        EXPECT_EQ( full_list.stations().size(), 1U );
    }

    // A name is used once: the second station with it is refused.
    //
    TEST_F( StartStationTest, RefusesANameThatIsTaken )
    {
        ASSERT_EQ( starter.start( "station-01", "ac-22-type2", kyiv ).result, StartResult::started );

        random.next = { std::vector<std::uint8_t>( 32, 0x02 ), { 0x00, 0x02 } };
        const StartOutcome outcome = starter.start( "station-01", "ac-22-type2", kyiv );

        EXPECT_EQ( outcome.result, StartResult::name_taken );
        EXPECT_FALSE( outcome.station );
        EXPECT_EQ( runtime.started.size(), 1U );
        EXPECT_EQ( stations.stations().size(), 1U );
    }

    // A runtime that fails: the station leaves the list, so its name is
    // free again, and what the runtime said is kept for the log.
    //
    TEST_F( StartStationTest, RemovesTheStationWhenTheRuntimeFails )
    {
        runtime.fails = true;

        const StartOutcome outcome = starter.start( "station-01", "ac-22-type2", kyiv );

        EXPECT_EQ( outcome.result, StartResult::runtime_unavailable );
        EXPECT_FALSE( outcome.station );
        EXPECT_EQ( outcome.runtime_failure, "the program ev-charging-station.exe was not found" );
        EXPECT_TRUE( stations.stations().empty() );

        runtime.fails = false;
        EXPECT_EQ( starter.start( "station-01", "ac-22-type2", kyiv ).result, StartResult::started );
    }

    // A station that is made "stopping" while its program starts has its
    // program handed to the stop of a program alone; the request does not
    // stop it itself, and still answers with the station as it was put in
    // the list.
    //
    TEST_F( StartStationTest, HandsTheProgramOverWhenTheStationIsStoppingOnceItStarted )
    {
        runtime.while_starting = [this]( const StationToStart& station )
        {
            stations.begin_stop( station.id );
        };

        const StartOutcome outcome = starter.start( "station-01", "ac-22-type2", kyiv );

        ASSERT_EQ( outcome.result, StartResult::started );
        EXPECT_EQ( outcome.station->state, StationState::starting );
        ASSERT_EQ( stopped_later.size(), 1U );
        EXPECT_EQ( stopped_later[0], outcome.station->id );
        EXPECT_TRUE( runtime.stopped.empty() );
    }

    // A station that has left the list while its program started has its
    // program handed over the same way.
    //
    TEST_F( StartStationTest, HandsTheProgramOverWhenTheStationIsGoneOnceItStarted )
    {
        runtime.while_starting = [this]( const StationToStart& station )
        {
            stations.begin_stop( station.id );
            stations.remove( station.id );
        };

        const StartOutcome outcome = starter.start( "station-01", "ac-22-type2", kyiv );

        ASSERT_EQ( outcome.result, StartResult::started );
        ASSERT_EQ( stopped_later.size(), 1U );
        EXPECT_EQ( stopped_later[0], outcome.station->id );
        EXPECT_TRUE( runtime.stopped.empty() );
        EXPECT_TRUE( stations.stations().empty() );
    }

    // The order that left a program running: the stop of the station comes
    // while its program starts, asks the runtime before the program is
    // there and finds nothing to end; the station is still "stopping" when
    // the start looks at it, and leaves the list only later. With the
    // stopper of the service the program is ended all the same.
    //
    TEST( StartAndStopStation, LeaveNoProgramRunningWhenTheStopCameWhileTheProgramStarted )
    {
        StillClock clock;
        StationList stations{ clock };
        RunningProgramsRuntime runtime;
        TestRandom random;
        StationStopper stopper{ stations, runtime, nullptr };
        StationStarter starter{
            stations,
            { profile( "ac-22-type2", Protocol::ocpp_1_6 ) },
            runtime,
            random,
            [&stopper]( const std::string& station_id )
            {
                stopper.stop_program( station_id );
            } };
        runtime.hold();
        runtime.while_starting = [&stopper, &runtime]( const StationToStart& station )
        {
            EXPECT_EQ( stopper.stop( station.id ).result, ev_charging::application::StopResult::stopping );
            runtime.wait_for_stops( 1 );
        };

        const StartOutcome outcome = starter.start( "station-01", "ac-22-type2", kyiv );
        ASSERT_EQ( outcome.result, StartResult::started );
        EXPECT_EQ( runtime.running().size(), 1U );

        runtime.let_go();
        stopper.wait_until_done();

        EXPECT_TRUE( stations.stations().empty() );
        EXPECT_TRUE( runtime.running().empty() );
    }
}  // namespace
