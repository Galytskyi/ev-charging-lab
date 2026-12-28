// Tests of the frame of OCPP-J: a CALL, a CALLRESULT and a CALLERROR are
// read and written, and a frame that is not JSON or not of the form of
// its message type is refused with the error code its CALLERROR carries.
//

#include "ocpp/frame.h"

#include <gtest/gtest.h>
#include <string>
#include <variant>

namespace
{
    using namespace ev_charging::ocpp;

    // Reads a frame that must be refused and gives back the error.
    //
    OcppError refusal_of( const std::string& text )
    {
        try
        {
            read_frame( text );
        }
        catch ( const OcppError& error )
        {
            return error;
        }
        ADD_FAILURE() << "the frame was read: " << text;

        return OcppError( ErrorCode::generic_error, "the frame was read" );
    }

    TEST( OcppFrame, ReadsACallWithItsIdActionAndPayload )
    {
        const Frame frame = read_frame( R"([2, "19223201", "Heartbeat", {}])" );

        const Call& call = std::get<Call>( frame );
        EXPECT_EQ( call.message_id, "19223201" );
        EXPECT_EQ( call.action, "Heartbeat" );
        EXPECT_EQ( call.payload, nlohmann::json::object() );
    }

    TEST( OcppFrame, ReadsACallResult )
    {
        const Frame frame = read_frame( R"([3,"1",{"currentTime":"2026-12-20T10:20:30Z"}])" );

        const CallResult& result = std::get<CallResult>( frame );
        EXPECT_EQ( result.message_id, "1" );
        EXPECT_EQ( result.payload.at( "currentTime" ), "2026-12-20T10:20:30Z" );
    }

    TEST( OcppFrame, ReadsACallError )
    {
        const Frame frame = read_frame( R"([4,"7","NotImplemented","Київ: unknown action",{}])" );

        const CallError& error = std::get<CallError>( frame );
        EXPECT_EQ( error.message_id, "7" );
        EXPECT_EQ( error.code, ErrorCode::not_implemented );
        EXPECT_EQ( error.description, "Київ: unknown action" );
    }

    TEST( OcppFrame, ReadsAnUnknownErrorCodeAsGenericError )
    {
        const Frame frame = read_frame( R"([4,"7","NoSuchCode","",{}])" );

        EXPECT_EQ( std::get<CallError>( frame ).code, ErrorCode::generic_error );
    }

    TEST( OcppFrame, WritesEachKindOfFrameAsOneLineWithoutSpaces )
    {
        EXPECT_EQ(
            write_frame( Call{ "19223201", "Heartbeat", nlohmann::json::object() } ),
            R"([2,"19223201","Heartbeat",{}])" );
        EXPECT_EQ( write_frame( CallResult{ "1", { { "status", "Accepted" } } } ), R"([3,"1",{"status":"Accepted"}])" );
        EXPECT_EQ(
            write_frame( CallError{ "2", ErrorCode::formation_violation, "bad", nlohmann::json::object() } ),
            R"([4,"2","FormationViolation","bad",{}])" );
    }

    TEST( OcppFrame, WritesAPayloadThatWasNotSetAsAnEmptyObject )
    {
        EXPECT_EQ( write_frame( CallResult{ "3", {} } ), R"([3,"3",{}])" );
        EXPECT_EQ(
            write_frame( CallError{ "4", ErrorCode::generic_error, "", {} } ), R"([4,"4","GenericError","",{}])" );
    }

    TEST( OcppFrame, KeepsTextOutsideAsciiOnTheRoundTrip )
    {
        const std::string text = write_frame( Call{ "Київ-1", "Heartbeat", { { "note", "Подъезд Crème 🔌" } } } );

        const Call call = std::get<Call>( read_frame( text ) );
        EXPECT_EQ( call.message_id, "Київ-1" );
        EXPECT_EQ( call.payload.at( "note" ), "Подъезд Crème 🔌" );
    }

    TEST( OcppFrame, TakesAMessageIdOf36CharactersOutsideAscii )
    {
        // 36 characters, 72 bytes: the limit counts characters.
        const std::string message_id = "ЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇЇ";

        EXPECT_EQ(
            std::get<Call>( read_frame( R"([2,")" + message_id + R"(","Heartbeat",{}])" ) ).message_id, message_id );
    }

    TEST( OcppFrame, RefusesTextThatIsNotJsonAsFormationViolation )
    {
        EXPECT_EQ( refusal_of( R"([2,"1","Heartbeat",{})" ).code(), ErrorCode::formation_violation );
        EXPECT_EQ( refusal_of( "" ).code(), ErrorCode::formation_violation );
    }

    TEST( OcppFrame, RefusesTextThatIsNotUtf8AsFormationViolation )
    {
        EXPECT_EQ(
            refusal_of( "[2,\"1\",\"Heartbeat\",{\"note\":\"\xC3\x28\"}]" ).code(), ErrorCode::formation_violation );
    }

    TEST( OcppFrame, RefusesJsonThatIsNotAFrameAsProtocolError )
    {
        EXPECT_EQ( refusal_of( R"({"type":2})" ).code(), ErrorCode::protocol_error );
        EXPECT_EQ( refusal_of( "[2]" ).code(), ErrorCode::protocol_error );
        EXPECT_EQ( refusal_of( R"(["2","1","Heartbeat",{}])" ).code(), ErrorCode::protocol_error );
        EXPECT_EQ( refusal_of( R"([2.0,"1","Heartbeat",{}])" ).code(), ErrorCode::protocol_error );
    }

    TEST( OcppFrame, RefusesAnUnknownMessageTypeWithTheMessageId )
    {
        const OcppError error = refusal_of( R"([5,"9","Heartbeat",{}])" );

        EXPECT_EQ( error.code(), ErrorCode::protocol_error );
        EXPECT_EQ( error.message_id(), "9" );
    }

    TEST( OcppFrame, RefusesAMessageIdThatIsANumber )
    {
        const OcppError error = refusal_of( R"([2,19223201,"Heartbeat",{}])" );

        EXPECT_EQ( error.code(), ErrorCode::protocol_error );
        EXPECT_EQ( error.message_id(), "" );
    }

    TEST( OcppFrame, RefusesAMessageIdThatIsEmptyOrLongerThan36Characters )
    {
        EXPECT_EQ( refusal_of( R"([2,"","Heartbeat",{}])" ).code(), ErrorCode::protocol_error );
        EXPECT_EQ(
            refusal_of( R"([2,"1234567890123456789012345678901234567","Heartbeat",{}])" ).code(),
            ErrorCode::protocol_error );
    }

    TEST( OcppFrame, RefusesAFrameWithTooFewOrTooManyElements )
    {
        EXPECT_EQ( refusal_of( R"([2,"1","Heartbeat"])" ).code(), ErrorCode::protocol_error );
        EXPECT_EQ( refusal_of( R"([3,"1",{},{}])" ).code(), ErrorCode::protocol_error );
        EXPECT_EQ( refusal_of( R"([4,"1","GenericError",{}])" ).code(), ErrorCode::protocol_error );
    }

    TEST( OcppFrame, RefusesAnActionThatIsNotTextAndAPayloadThatIsNotAnObject )
    {
        const OcppError action = refusal_of( R"([2,"5",17,{}])" );
        EXPECT_EQ( action.code(), ErrorCode::protocol_error );
        EXPECT_EQ( action.message_id(), "5" );

        EXPECT_EQ( refusal_of( R"([2,"6","Heartbeat",[]])" ).code(), ErrorCode::protocol_error );
        EXPECT_EQ( refusal_of( R"([3,"6",null])" ).code(), ErrorCode::protocol_error );
        EXPECT_EQ( refusal_of( R"([4,"6","GenericError","",[]])" ).code(), ErrorCode::protocol_error );
    }

    TEST( OcppFrame, GivesTheMessageTypeOfARefusedFrameOnceItIsRead )
    {
        EXPECT_EQ( refusal_of( R"([2,"5",17,{}])" ).message_type(), MessageType::call );
        EXPECT_EQ( refusal_of( R"([2,5,"Heartbeat",{}])" ).message_type(), MessageType::call );
        EXPECT_EQ( refusal_of( R"([3,"6",null])" ).message_type(), MessageType::call_result );
        EXPECT_EQ( refusal_of( R"([3,6,{}])" ).message_type(), MessageType::call_result );
        EXPECT_EQ( refusal_of( R"([4,"6","GenericError","",[]])" ).message_type(), MessageType::call_error );
        EXPECT_EQ( refusal_of( R"([5,"6",{}])" ).message_type(), MessageType::unknown );
        EXPECT_EQ( refusal_of( R"(["3","6",{}])" ).message_type(), MessageType::unknown );
        EXPECT_EQ( refusal_of( "not json" ).message_type(), MessageType::unknown );
    }

    TEST( OcppFrame, AnswersARefusedFrameWithACallErrorOfItsIdAndCode )
    {
        const CallError answer = call_error_for( refusal_of( R"([2,"8","Heartbeat",[]])" ) );

        EXPECT_EQ( write_frame( answer ), R"([4,"8","ProtocolError","the payload must be an object in { }",{}])" );
    }

    TEST( OcppFrame, AnswersAFrameWithoutAReadableMessageIdWithTheIdMinusOne )
    {
        EXPECT_EQ( call_error_for( refusal_of( R"([2,19223201,"Heartbeat",{}])" ) ).message_id, "-1" );
        EXPECT_EQ( call_error_for( refusal_of( R"([2,"","Heartbeat",{}])" ) ).message_id, "-1" );
        EXPECT_EQ(
            call_error_for( refusal_of( R"([2,"1234567890123456789012345678901234567","Heartbeat",{}])" ) ).message_id,
            "-1" );
        EXPECT_EQ( call_error_for( refusal_of( "not json" ) ).message_id, "-1" );
    }
}  // namespace
