// Tests the answers of the service to the OCPP 1.6J frames of a station:
// a BootNotification is accepted with the time and the interval of 10 s,
// a StatusNotification sets the state of the connector, a Heartbeat gets
// the time, a broken CALL or a station that is not in the list gets a
// CALLERROR, and an answer of the station, broken or not, gets none. The
// answers are read back as JSON, so the test does not
// depend on the order of the fields.
//

#include "application/station_list.h"
#include "infrastructure/station_messages.h"
#include "infrastructure/system_clock.h"
#include "ocpp/protocol_1_6.h"

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <optional>
#include <regex>
#include <string>

namespace
{
    using ev_charging::domain::ConnectorState;
    using ev_charging::domain::StationState;
    using nlohmann::json;

    // The station of the tests.
    //
    const std::string station_id = "st-7f3a";

    // A time of an answer: "2026-12-20T10:20:30Z".
    //
    const std::regex utc_time_pattern( "[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z" );

    // A list with the station of the tests, of the profile with one
    // connector, and the messages of OCPP 1.6J on it.
    //
    class StationMessagesTest : public testing::Test
    {
    protected:
        StationMessagesTest()
        {
            ev_charging::domain::StationProfile profile;
            profile.id = "ac-22-type2";
            profile.connectors = { { 1, ev_charging::domain::ConnectorType::type2, 22 } };
            EXPECT_EQ(
                stations.add( station_id, "station-01", "token", profile ),
                ev_charging::application::AddResult::added );
        }

        // The answer to a frame of the station of the tests, as JSON.
        //
        json answer( const std::string& frame ) const
        {
            const std::optional<std::string> text = messages.answer( station_id, frame );
            EXPECT_TRUE( text ) << frame;

            return text ? json::parse( *text ) : json();
        }

        ev_charging::infrastructure::SystemClock clock;
        ev_charging::application::StationList stations{ clock };
        ev_charging::ocpp::Ocpp16Protocol protocol;
        ev_charging::infrastructure::StationMessages messages{ protocol, stations };
    };

    // The boot is accepted with the time and the interval of 10 s, and the
    // station is online.
    //
    TEST_F( StationMessagesTest, AcceptsTheBootWithTheTimeAndTheInterval )
    {
        const json result =
            answer( R"([2,"1","BootNotification",{"chargePointVendor":"Київ Crème","chargePointModel":"AC-22"}])" );
        ASSERT_EQ( result.size(), 3U );
        EXPECT_EQ( result[0], 3 );
        EXPECT_EQ( result[1], "1" );
        EXPECT_EQ( result[2]["status"], "Accepted" );
        EXPECT_EQ( result[2]["interval"], 10 );
        EXPECT_TRUE( std::regex_match( result[2]["currentTime"].get<std::string>(), utc_time_pattern ) );

        EXPECT_EQ( stations.find( station_id )->state, StationState::online );
    }

    // A status sets the state of the connector and is answered with an
    // empty object; a heartbeat gets the time and sets the last heartbeat.
    //
    TEST_F( StationMessagesTest, AnswersStatusAndHeartbeat )
    {
        answer( R"([2,"1","BootNotification",{"chargePointVendor":"V","chargePointModel":"M"}])" );

        const json status =
            answer( R"([2,"2","StatusNotification",{"connectorId":1,"errorCode":"NoError","status":"Available"}])" );
        EXPECT_EQ( status, json::parse( R"([3,"2",{}])" ) );

        const json heartbeat = answer( R"([2,"3","Heartbeat",{}])" );
        ASSERT_EQ( heartbeat.size(), 3U );
        EXPECT_EQ( heartbeat[1], "3" );
        EXPECT_TRUE( std::regex_match( heartbeat[2]["currentTime"].get<std::string>(), utc_time_pattern ) );

        const auto station = stations.find( station_id );
        ASSERT_TRUE( station );
        EXPECT_EQ( station->connectors[0].state, ConnectorState::available );
        EXPECT_TRUE( station->last_heartbeat_at );
    }

    // A frame that is not JSON and an action OCPP 1.6J does not read here
    // get a CALLERROR and change nothing.
    //
    TEST_F( StationMessagesTest, RefusesABrokenFrameWithACallError )
    {
        const json broken = answer( "not json" );
        ASSERT_GE( broken.size(), 3U );
        EXPECT_EQ( broken[0], 4 );
        EXPECT_EQ( broken[2], "FormationViolation" );

        const json unknown = answer( R"([2,"9","DataTransfer",{"vendorId":"V"}])" );
        ASSERT_GE( unknown.size(), 3U );
        EXPECT_EQ( unknown[0], 4 );
        EXPECT_EQ( unknown[1], "9" );
        EXPECT_EQ( unknown[2], "NotImplemented" );

        EXPECT_EQ( stations.find( station_id )->state, StationState::starting );
    }

    // A station that is not in the list gets a GenericError for its call.
    //
    TEST_F( StationMessagesTest, AnswersAStationThatIsNotInTheListWithAnError )
    {
        const std::optional<std::string> text = messages.answer( "st-0000", R"([2,"1","Heartbeat",{}])" );
        ASSERT_TRUE( text );
        const json error = json::parse( *text );
        ASSERT_GE( error.size(), 3U );
        EXPECT_EQ( error[0], 4 );
        EXPECT_EQ( error[1], "1" );
        EXPECT_EQ( error[2], "GenericError" );
    }

    // A CALLRESULT of the station answers no CALL of the service: it gets
    // no answer.
    //
    TEST_F( StationMessagesTest, GivesNoAnswerToAnAnswer )
    {
        EXPECT_FALSE( messages.answer( station_id, R"([3,"5",{}])" ) );
    }

    // A broken CALLRESULT or CALLERROR gets no CALLERROR either: OCPP-J
    // answers only a CALL. It is logged, dropped and changes nothing.
    //
    TEST_F( StationMessagesTest, GivesNoAnswerToABrokenAnswer )
    {
        EXPECT_FALSE( messages.answer( station_id, R"([3,"7","x"])" ) );
        EXPECT_FALSE( messages.answer( station_id, R"([4,"7","GenericError","",[]])" ) );
        EXPECT_FALSE( messages.answer( station_id, R"([3,7,{}])" ) );

        EXPECT_EQ( stations.find( station_id )->state, StationState::starting );
    }
}  // namespace
