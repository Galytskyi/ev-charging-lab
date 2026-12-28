// Tests of OCPP 1.6J behind the interface of the protocol: every message
// of a station is read into its event, every refused frame gets the
// CALLERROR of its error code and message id, a broken answer of the
// station gets none, and every event and answer
// is written as the frame of OCPP 1.6J.
//

#include "domain/station_events.h"
#include "ocpp/frame.h"
#include "ocpp/protocol_1_6.h"
#include "test_data.h"

#include <chrono>
#include <gtest/gtest.h>
#include <string>
#include <variant>

namespace
{
    using namespace ev_charging;
    using namespace ev_charging::ocpp;

    // 2026-12-20T10:20:30Z.
    //
    const UtcTime example_time = UtcTime( std::chrono::seconds( 1797762030 ) );

    // The protocol under test, behind its interface.
    //
    const Ocpp16Protocol ocpp_1_6{};
    const IOcppProtocol& protocol = ocpp_1_6;

    // The event of a frame that must be read into one.
    //
    domain::StationEvent event_of( const std::string& text )
    {
        const IncomingFrame frame = protocol.read_station_frame( text );
        if ( const auto* refused = std::get_if<RefusedFrame>( &frame ) )
        {
            ADD_FAILURE() << "refused: " << refused->description;
        }

        return std::get<EventCall>( frame ).event;
    }

    // The frame that answers a frame which must be refused.
    //
    RefusedFrame refusal_of( const std::string& text )
    {
        const IncomingFrame frame = protocol.read_station_frame( text );
        EXPECT_TRUE( std::holds_alternative<RefusedFrame>( frame ) ) << "not refused: " << text;

        return std::holds_alternative<RefusedFrame>( frame ) ? std::get<RefusedFrame>( frame ) : RefusedFrame{};
    }

    TEST( OcppProtocol16, IsTheSubprotocolOcpp16 )
    {
        EXPECT_EQ( protocol.subprotocol(), "ocpp1.6" );
    }

    TEST( OcppProtocol16, ReadsEveryValidCallOfTheTestDataIntoAnEvent )
    {
        int events = 0;
        for ( const auto& line : test_data::read_lines( "valid-frames.txt", 0 ) )
        {
            SCOPED_TRACE( "valid-frames.txt:" + std::to_string( line.number ) );
            const IncomingFrame frame = protocol.read_station_frame( line.frame );
            if ( const auto* refused = std::get_if<RefusedFrame>( &frame ) )
            {
                ADD_FAILURE() << refused->description;
            }
            events += std::holds_alternative<EventCall>( frame ) ? 1 : 0;
        }

        // Two boots, three changes of state and one heartbeat.
        EXPECT_EQ( events, 6 );
    }

    TEST( OcppProtocol16, AnswersEveryInvalidCallOfTheTestDataWithTheCallErrorOfItsLine )
    {
        for ( const auto& line : test_data::read_lines( "invalid-calls.txt", 1 ) )
        {
            SCOPED_TRACE( "invalid-calls.txt:" + std::to_string( line.number ) );
            const RefusedFrame refused = refusal_of( line.frame );
            EXPECT_EQ( error_code_name( refused.code ), line.words[0] );

            const CallError answer = std::get<CallError>( read_frame( refused.answer ) );
            EXPECT_EQ( answer.code, refused.code );
            EXPECT_EQ( answer.description, refused.description );
        }
    }

    TEST( OcppProtocol16, AnswersARefusedPayloadWithTheMessageIdOfItsCall )
    {
        const RefusedFrame refused = refusal_of( R"([2,"Київ-7","BootNotification",{"chargePointModel":"AC-22"}])" );

        EXPECT_EQ( refused.answer, R"([4,"Київ-7","ProtocolError","chargePointVendor: the field is required",{}])" );
    }

    TEST( OcppProtocol16, AnswersAnUnknownActionWithNotImplemented )
    {
        const RefusedFrame refused = refusal_of( R"([2,"16","StartTransaction",{}])" );

        EXPECT_EQ( refused.answer, R"([4,"16","NotImplemented","the action StartTransaction is not known",{}])" );
    }

    TEST( OcppProtocol16, ReadsBootNotificationIntoTheBootOfTheStation )
    {
        const domain::StationEvent event = event_of(
            R"([2,"1","BootNotification",{"chargePointVendor":"Київ Подъезд Crème 🔌","chargePointModel":"AC-22","chargePointSerialNumber":"SN-1","firmwareVersion":"1.2.0"}])" );

        const auto& booted = std::get<domain::StationBooted>( event );
        EXPECT_EQ( booted.vendor, "Київ Подъезд Crème 🔌" );
        EXPECT_EQ( booted.model, "AC-22" );
        EXPECT_EQ( booted.serial_number, "SN-1" );
        EXPECT_EQ( booted.firmware_version, "1.2.0" );
    }

    TEST( OcppProtocol16, ReadsHeartbeat )
    {
        EXPECT_TRUE(
            std::holds_alternative<domain::StationHeartbeat>( event_of( R"([2,"19223201","Heartbeat",{}])" ) ) );
    }

    TEST( OcppProtocol16, ReadsConnectorZeroAsTheWholeStation )
    {
        const auto changed = std::get<domain::ConnectorStateChanged>( event_of(
            R"([2,"3","StatusNotification",{"connectorId":0,"errorCode":"NoError","status":"Unavailable"}])" ) );

        EXPECT_EQ( changed.connector_id, domain::whole_station_connector_id );
        EXPECT_EQ( changed.state, domain::ConnectorState::unavailable );
        EXPECT_EQ( changed.error, domain::ConnectorError::none );
    }

    TEST( OcppProtocol16, ReadsAFaultedConnectorWithItsErrorAndNote )
    {
        const auto changed = std::get<domain::ConnectorStateChanged>( event_of(
            R"([2,"5","StatusNotification",{"connectorId":2,"errorCode":"GroundFailure","status":"Faulted","info":"Подъезд 2"}])" ) );

        EXPECT_EQ( changed.connector_id, 2 );
        EXPECT_EQ( changed.state, domain::ConnectorState::faulted );
        EXPECT_EQ( changed.error, domain::ConnectorError::ground_failure );
        EXPECT_EQ( changed.info, "Подъезд 2" );
        EXPECT_EQ( domain::connector_state_name( changed.state ), "faulted" );
    }

    TEST( OcppProtocol16, TakesAnAnswerOfTheStationApart )
    {
        const IncomingFrame frame = protocol.read_station_frame( R"([3,"s-1",{}])" );

        EXPECT_EQ( std::get<AnswerFrame>( frame ).message_id, "s-1" );
    }

    TEST( OcppProtocol16, DropsABrokenAnswerOfTheStationWithoutACallError )
    {
        for ( const std::string text : {
                  R"([3,"7","x"])",
                  R"([3,"7",{},{}])",
                  R"([4,"7","GenericError","",[]])",
                  R"([4,"7",17,"",{}])",
                  R"([3,7,{}])",
              } )
        {
            SCOPED_TRACE( text );
            const IncomingFrame frame = protocol.read_station_frame( text );
            ASSERT_TRUE( std::holds_alternative<BrokenAnswerFrame>( frame ) );
            EXPECT_EQ( std::get<BrokenAnswerFrame>( frame ).code, ErrorCode::protocol_error );
        }

        EXPECT_EQ( std::get<BrokenAnswerFrame>( protocol.read_station_frame( R"([3,"7","x"])" ) ).message_id, "7" );
    }

    TEST( OcppProtocol16, WritesEachEventAsTheCallOfItsMessage )
    {
        EXPECT_EQ(
            protocol.write_event( "1", domain::StationBooted{ "Київ Crème", "AC-22", {}, "1.2.0" } ),
            R"([2,"1","BootNotification",{"chargePointModel":"AC-22","chargePointVendor":"Київ Crème","firmwareVersion":"1.2.0"}])" );
        EXPECT_EQ( protocol.write_event( "19223201", domain::StationHeartbeat{} ), R"([2,"19223201","Heartbeat",{}])" );
        EXPECT_EQ(
            protocol.write_event(
                "3",
                domain::ConnectorStateChanged{
                    1, domain::ConnectorState::suspended_by_car, domain::ConnectorError::none, {} } ),
            R"([2,"3","StatusNotification",{"connectorId":1,"errorCode":"NoError","status":"SuspendedEV"}])" );
    }

    TEST( OcppProtocol16, ReadsBackTheEventItWrites )
    {
        const domain::ConnectorStateChanged sent{
            3, domain::ConnectorState::suspended_by_station, domain::ConnectorError::card_reader, "Crème" };

        const auto read = std::get<domain::ConnectorStateChanged>( event_of( protocol.write_event( "4", sent ) ) );
        EXPECT_EQ( read.connector_id, sent.connector_id );
        EXPECT_EQ( read.state, sent.state );
        EXPECT_EQ( read.error, sent.error );
        EXPECT_EQ( read.info, sent.info );
    }

    TEST( OcppProtocol16, RefusesToWriteAnEventThatBreaksARule )
    {
        EXPECT_THROW(
            protocol.write_event( "1", domain::StationBooted{ "Київ Подъезд Crème 🔌!", "AC-22", {}, {} } ), OcppError );
        EXPECT_THROW( protocol.write_event( "", domain::StationHeartbeat{} ), OcppError );
        EXPECT_THROW(
            protocol.write_event( "1", domain::ConnectorStateChanged{ -1, domain::ConnectorState::available, {}, {} } ),
            OcppError );
    }

    TEST( OcppProtocol16, AnswersEachEventWithTheCallResultOfItsMessage )
    {
        const ServiceAnswer answer{ example_time, BootAnswer::accepted, 10 };

        EXPECT_EQ(
            protocol.write_answer( "1", domain::StationBooted{ "Crème", "AC-22", {}, {} }, answer ),
            R"([3,"1",{"currentTime":"2026-12-20T10:20:30Z","interval":10,"status":"Accepted"}])" );
        EXPECT_EQ(
            protocol.write_answer( "2", domain::StationHeartbeat{}, answer ),
            R"([3,"2",{"currentTime":"2026-12-20T10:20:30Z"}])" );
        EXPECT_EQ( protocol.write_answer( "3", domain::ConnectorStateChanged{}, answer ), R"([3,"3",{}])" );
    }

    TEST( OcppProtocol16, AnswersABootThatIsRejected )
    {
        const ServiceAnswer answer{ example_time, BootAnswer::rejected, 60 };

        EXPECT_EQ(
            protocol.write_answer( "1", domain::StationBooted{ "Crème", "AC-22", {}, {} }, answer ),
            R"([3,"1",{"currentTime":"2026-12-20T10:20:30Z","interval":60,"status":"Rejected"}])" );
    }
}  // namespace
