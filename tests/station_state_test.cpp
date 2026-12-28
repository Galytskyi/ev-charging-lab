// Tests the rules of the station states: a boot makes a starting station
// online, silence makes it failed or offline after its timeout, and a
// message brings an offline station back. The rules take the time that
// passed as values, so no test waits.
//

#include "domain/station_state.h"

#include <chrono>
#include <gtest/gtest.h>

namespace
{
    using ev_charging::domain::boot_timeout;
    using ev_charging::domain::silence_timeout;
    using ev_charging::domain::state_after_message;
    using ev_charging::domain::state_after_waiting;
    using ev_charging::domain::StationState;
    using namespace std::chrono_literals;

    // The timeouts the service promises its stations: 30 s to boot, and
    // three heartbeat intervals of 10 s of silence.
    //
    TEST( StationState, TimeoutsAreThirtySeconds )
    {
        EXPECT_EQ( boot_timeout, 30s );
        EXPECT_EQ( ev_charging::domain::heartbeat_interval, 10s );
        EXPECT_EQ( silence_timeout, 30s );
    }

    // Every state has the word the API writes.
    //
    TEST( StationState, NamesEveryState )
    {
        using ev_charging::domain::station_state_name;
        EXPECT_EQ( station_state_name( StationState::starting ), "starting" );
        EXPECT_EQ( station_state_name( StationState::online ), "online" );
        EXPECT_EQ( station_state_name( StationState::offline ), "offline" );
        EXPECT_EQ( station_state_name( StationState::failed ), "failed" );
        EXPECT_EQ( station_state_name( StationState::stopping ), "stopping" );
    }

    // A boot makes a starting station online; a heartbeat or a status
    // before the boot leaves it starting.
    //
    TEST( StationState, BootMakesAStartingStationOnline )
    {
        EXPECT_EQ( state_after_message( StationState::starting, true ), StationState::online );
        EXPECT_EQ( state_after_message( StationState::starting, false ), StationState::starting );
    }

    // Any message, a boot or another one, brings an offline station back
    // online, and keeps an online station online.
    //
    TEST( StationState, AnyMessageMakesAnOfflineStationOnline )
    {
        EXPECT_EQ( state_after_message( StationState::offline, false ), StationState::online );
        EXPECT_EQ( state_after_message( StationState::offline, true ), StationState::online );
        EXPECT_EQ( state_after_message( StationState::online, false ), StationState::online );
        EXPECT_EQ( state_after_message( StationState::online, true ), StationState::online );
    }

    // A failed station stays failed whatever it sends, and its boot is
    // refused; a boot is accepted in every other state.
    //
    TEST( StationState, FailedIsFinal )
    {
        EXPECT_EQ( state_after_message( StationState::failed, true ), StationState::failed );
        EXPECT_EQ( state_after_message( StationState::failed, false ), StationState::failed );
        EXPECT_EQ( state_after_waiting( StationState::failed, 1h, 1h ), StationState::failed );

        EXPECT_FALSE( ev_charging::domain::accepts_boot( StationState::failed ) );
        EXPECT_TRUE( ev_charging::domain::accepts_boot( StationState::starting ) );
        EXPECT_TRUE( ev_charging::domain::accepts_boot( StationState::online ) );
        EXPECT_TRUE( ev_charging::domain::accepts_boot( StationState::offline ) );
    }

    // A stopping station stays stopping whatever it sends and however
    // long it is silent, and its boot is refused: it only leaves the list.
    //
    TEST( StationState, StoppingIsFinal )
    {
        EXPECT_EQ( state_after_message( StationState::stopping, true ), StationState::stopping );
        EXPECT_EQ( state_after_message( StationState::stopping, false ), StationState::stopping );
        EXPECT_EQ( state_after_waiting( StationState::stopping, 1h, 1h ), StationState::stopping );

        EXPECT_FALSE( ev_charging::domain::accepts_boot( StationState::stopping ) );
    }

    // A station without a boot is starting until 30 s after its start and
    // failed from then on, whatever else it sent.
    //
    TEST( StationState, NoBootWithinThirtySecondsMakesItFailed )
    {
        EXPECT_EQ( state_after_waiting( StationState::starting, 29999ms, 0s ), StationState::starting );
        EXPECT_EQ( state_after_waiting( StationState::starting, 30s, 0s ), StationState::failed );
        EXPECT_EQ( state_after_waiting( StationState::starting, 31s, 31s ), StationState::failed );
    }

    // An online station is online until it has been silent for 30 s, and
    // offline from then on; the time since its start does not matter.
    //
    TEST( StationState, SilenceOfThreeIntervalsMakesItOffline )
    {
        EXPECT_EQ( state_after_waiting( StationState::online, 1h, 29999ms ), StationState::online );
        EXPECT_EQ( state_after_waiting( StationState::online, 1h, 30s ), StationState::offline );
        EXPECT_EQ( state_after_waiting( StationState::offline, 1h, 1h ), StationState::offline );
    }
}  // namespace
