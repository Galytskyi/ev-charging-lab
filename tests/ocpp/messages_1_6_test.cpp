// Tests of the messages BootNotification, Heartbeat and StatusNotification
// of OCPP 1.6J: the valid frames of tests/data/ocpp/1.6/ are read, the
// invalid ones are refused with the error code of their line, and every
// message is written and read back with its fields, text outside ASCII
// included.
//

#include "ocpp/frame.h"
#include "ocpp/messages_1_6.h"
#include "test_data.h"

#include <chrono>
#include <gtest/gtest.h>
#include <map>
#include <string>
#include <variant>

namespace
{
    using namespace ev_charging::ocpp;
    using namespace ev_charging::ocpp::v16;

    // 2026-12-20T10:20:30Z.
    //
    const UtcTime example_time = UtcTime( std::chrono::seconds( 1797762030 ) );

    // Reads the payload of a CALL by its action. An action that is none
    // of the three messages is refused as NotImplemented, as the service
    // refuses it.
    //
    void read_call_payload( const Call& call )
    {
        if ( call.action == boot_notification_action )
        {
            read_boot_notification_request( call.payload );
        }
        else if ( call.action == heartbeat_action )
        {
            read_heartbeat_request( call.payload );
        }
        else if ( call.action == status_notification_action )
        {
            read_status_notification_request( call.payload );
        }
        else
        {
            throw OcppError( ErrorCode::not_implemented, "unknown action", call.message_id );
        }
    }

    // Reads the payload of a CALLRESULT by the action of the CALL it
    // answers.
    //
    void read_result_payload( const std::string& action, const CallResult& result )
    {
        if ( action == boot_notification_action )
        {
            read_boot_notification_response( result.payload );
        }
        else if ( action == heartbeat_action )
        {
            read_heartbeat_response( result.payload );
        }
        else if ( action == status_notification_action )
        {
            read_status_notification_response( result.payload );
        }
        else
        {
            ADD_FAILURE() << "no response of the action " << action;
        }
    }

    // The error code of a frame or a payload that is refused; GenericError
    // and a failure of the test when it is read.
    //
    template <typename Read> std::string refusal_code( const Read& read )
    {
        try
        {
            read();
        }
        catch ( const OcppError& error )
        {
            return std::string( error_code_name( error.code() ) );
        }
        ADD_FAILURE() << "the frame or the payload was read";

        return "GenericError";
    }

    // The description of a payload that is refused.
    //
    template <typename Read> std::string refusal_description( const Read& read )
    {
        try
        {
            read();
        }
        catch ( const OcppError& error )
        {
            return error.what();
        }
        ADD_FAILURE() << "the payload was read";

        return {};
    }

    TEST( OcppMessages16, ReadsEveryValidFrameOfTheTestData )
    {
        // The action of every CALL by its message id, so a CALLRESULT is
        // read as the answer of its CALL.
        std::map<std::string, std::string> actions;
        for ( const auto& line : test_data::read_lines( "valid-frames.txt", 0 ) )
        {
            SCOPED_TRACE( "valid-frames.txt:" + std::to_string( line.number ) );
            try
            {
                const Frame frame = read_frame( line.frame );
                if ( const auto* call = std::get_if<Call>( &frame ) )
                {
                    read_call_payload( *call );
                    actions[call->message_id] = call->action;
                }
                else
                {
                    const CallResult& result = std::get<CallResult>( frame );
                    ASSERT_EQ( actions.count( result.message_id ), 1U ) << "no CALL with the id " << result.message_id;
                    read_result_payload( actions[result.message_id], result );
                }
            }
            catch ( const OcppError& error )
            {
                ADD_FAILURE() << error_code_name( error.code() ) << ": " << error.what();
            }
        }
    }

    TEST( OcppMessages16, RefusesEveryInvalidCallOfTheTestDataWithItsErrorCode )
    {
        for ( const auto& line : test_data::read_lines( "invalid-calls.txt", 1 ) )
        {
            SCOPED_TRACE( "invalid-calls.txt:" + std::to_string( line.number ) );
            EXPECT_EQ(
                refusal_code(
                    [&]
                    {
                        read_call_payload( std::get<Call>( read_frame( line.frame ) ) );
                    } ),
                line.words[0] );
        }
    }

    TEST( OcppMessages16, RefusesEveryInvalidResultOfTheTestDataWithItsErrorCode )
    {
        for ( const auto& line : test_data::read_lines( "invalid-results.txt", 2 ) )
        {
            SCOPED_TRACE( "invalid-results.txt:" + std::to_string( line.number ) );
            EXPECT_EQ(
                refusal_code(
                    [&]
                    {
                        read_result_payload( line.words[1], std::get<CallResult>( read_frame( line.frame ) ) );
                    } ),
                line.words[0] );
        }
    }

    TEST( OcppMessages16, WritesAndReadsBootNotificationWithEveryField )
    {
        BootNotificationRequest request;
        request.charge_point_vendor = "Київ Подъезд Crème 🔌";
        request.charge_point_model = "DC-150-CCS2";
        request.charge_point_serial_number = "SN-0001";
        request.charge_box_serial_number = "CB-0001";
        request.firmware_version = "1.2.0";
        request.iccid = "8938001234567890123";
        request.imsi = "255011234567890";
        request.meter_type = "Лічильник AC";
        request.meter_serial_number = "M-0001";

        const nlohmann::json payload = write_boot_notification_request( request );
        EXPECT_EQ( payload.at( "chargePointVendor" ), "Київ Подъезд Crème 🔌" );
        EXPECT_EQ( payload.size(), 9U );

        const BootNotificationRequest read = read_boot_notification_request( payload );
        EXPECT_EQ( read.charge_point_vendor, request.charge_point_vendor );
        EXPECT_EQ( read.charge_point_model, request.charge_point_model );
        EXPECT_EQ( read.meter_type, request.meter_type );
        EXPECT_EQ( read.meter_serial_number, request.meter_serial_number );
    }

    TEST( OcppMessages16, WritesOnlyTheOptionalFieldsThatHaveAValue )
    {
        const nlohmann::json payload = write_boot_notification_request( { "Crème", "AC-7", {}, {}, "1.0" } );

        EXPECT_EQ(
            payload,
            nlohmann::json::parse(
                R"({"chargePointVendor":"Crème","chargePointModel":"AC-7","firmwareVersion":"1.0"})" ) );
    }

    TEST( OcppMessages16, RefusesToWriteAVendorOf21CharactersAndNamesTheField )
    {
        const BootNotificationRequest request{ "Київ Подъезд Crème 🔌!", "AC-22" };

        EXPECT_EQ(
            refusal_code(
                [&]
                {
                    write_boot_notification_request( request );
                } ),
            "TypeConstraintViolation" );
        EXPECT_EQ(
            refusal_description(
                [&]
                {
                    write_boot_notification_request( request );
                } ),
            "chargePointVendor: the value must have at most 20 characters" );
    }

    TEST( OcppMessages16, WritesTheAnswerToBootNotificationWithATimeInWholeSeconds )
    {
        const nlohmann::json payload = write_boot_notification_response(
            { RegistrationStatus::accepted, example_time + std::chrono::milliseconds( 250 ), 10 } );

        EXPECT_EQ(
            payload,
            nlohmann::json::parse( R"({"status":"Accepted","currentTime":"2026-12-20T10:20:30Z","interval":10})" ) );
    }

    TEST( OcppMessages16, ReadsEveryRegistrationStatus )
    {
        const auto status_of = []( const std::string& word )
        {
            return read_boot_notification_response(
                       { { "status", word }, { "currentTime", "2026-12-20T10:20:30Z" }, { "interval", 0 } } )
                .status;
        };

        EXPECT_EQ( status_of( "Accepted" ), RegistrationStatus::accepted );
        EXPECT_EQ( status_of( "Pending" ), RegistrationStatus::pending );
        EXPECT_EQ( status_of( "Rejected" ), RegistrationStatus::rejected );
    }

    TEST( OcppMessages16, WritesAndReadsHeartbeat )
    {
        EXPECT_EQ( write_heartbeat_request( {} ), nlohmann::json::object() );
        EXPECT_EQ( read_heartbeat_response( write_heartbeat_response( { example_time } ) ).current_time, example_time );
    }

    TEST( OcppMessages16, ReadsStatusNotificationOfTheWholeStation )
    {
        const StatusNotificationRequest request = read_status_notification_request(
            nlohmann::json::parse( R"({"connectorId":0,"errorCode":"NoError","status":"Unavailable"})" ) );

        EXPECT_EQ( request.connector_id, 0 );
        EXPECT_EQ( request.error_code, ChargePointErrorCode::no_error );
        EXPECT_EQ( request.status, ChargePointStatus::unavailable );
        EXPECT_FALSE( request.info );
        EXPECT_FALSE( request.timestamp );
    }

    TEST( OcppMessages16, WritesAndReadsStatusNotificationWithEveryField )
    {
        const StatusNotificationRequest request{
            2,
            ChargePointErrorCode::ev_communication_error,
            ChargePointStatus::suspended_evse,
            "Подъезд 2",
            example_time,
            "Crème",
            "E-17" };

        const nlohmann::json payload = write_status_notification_request( request );
        EXPECT_EQ( payload.at( "errorCode" ), "EVCommunicationError" );
        EXPECT_EQ( payload.at( "status" ), "SuspendedEVSE" );
        EXPECT_EQ( payload.at( "timestamp" ), "2026-12-20T10:20:30Z" );

        const StatusNotificationRequest read = read_status_notification_request( payload );
        EXPECT_EQ( read.connector_id, 2 );
        EXPECT_EQ( read.error_code, request.error_code );
        EXPECT_EQ( read.status, request.status );
        EXPECT_EQ( read.info, request.info );
        EXPECT_EQ( read.timestamp, request.timestamp );
        EXPECT_EQ( read.vendor_id, request.vendor_id );
        EXPECT_EQ( read.vendor_error_code, request.vendor_error_code );
    }

    TEST( OcppMessages16, RefusesToWriteANegativeConnectorId )
    {
        StatusNotificationRequest request;
        request.connector_id = -1;

        EXPECT_EQ(
            refusal_code(
                [&]
                {
                    write_status_notification_request( request );
                } ),
            "PropertyConstraintViolation" );
    }

    TEST( OcppMessages16, RefusesAConnectorIdAboveTheLargestInt )
    {
        const auto code_of = []( const std::string& number )
        {
            return refusal_code(
                [&]
                {
                    read_status_notification_request( nlohmann::json::parse(
                        R"({"connectorId":)" + number + R"(,"errorCode":"NoError","status":"Available"})" ) );
                } );
        };

        EXPECT_EQ( code_of( "2147483648" ), "PropertyConstraintViolation" );
        EXPECT_EQ( code_of( "18446744073709551615" ), "PropertyConstraintViolation" );
    }

    TEST( OcppMessages16, AnswersStatusNotificationWithAnEmptyPayload )
    {
        EXPECT_EQ( write_status_notification_response( {} ), nlohmann::json::object() );
        EXPECT_NO_THROW( read_status_notification_response( nlohmann::json::object() ) );
    }
}  // namespace
