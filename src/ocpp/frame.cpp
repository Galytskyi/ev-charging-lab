#include "ocpp/frame.h"

#include "domain/utf8_text.h"

#include <array>
#include <cstdint>
#include <utility>

namespace ev_charging::ocpp
{
    namespace
    {
        // The message types of OCPP-J, the first element of every frame.
        //
        constexpr std::int64_t call_type = 2;
        constexpr std::int64_t call_result_type = 3;
        constexpr std::int64_t call_error_type = 4;

        // The number of elements of each kind of frame, the message type
        // included.
        //
        constexpr std::size_t call_size = 4;
        constexpr std::size_t call_result_size = 3;
        constexpr std::size_t call_error_size = 5;

        // Every error code with its word in a frame.
        //
        constexpr std::array<std::pair<ErrorCode, std::string_view>, 10> error_code_names = { {
            { ErrorCode::not_implemented, "NotImplemented" },
            { ErrorCode::not_supported, "NotSupported" },
            { ErrorCode::internal_error, "InternalError" },
            { ErrorCode::protocol_error, "ProtocolError" },
            { ErrorCode::security_error, "SecurityError" },
            { ErrorCode::formation_violation, "FormationViolation" },
            { ErrorCode::property_constraint_violation, "PropertyConstraintViolation" },
            { ErrorCode::occurence_constraint_violation, "OccurenceConstraintViolation" },
            { ErrorCode::type_constraint_violation, "TypeConstraintViolation" },
            { ErrorCode::generic_error, "GenericError" },
        } };

        // The error code of a word of a frame; GenericError for a word
        // that OCPP does not have.
        //
        ErrorCode error_code_from_name( const std::string_view name )
        {
            for ( const auto& [code, code_name] : error_code_names )
            {
                if ( code_name == name )
                {
                    return code;
                }
            }

            return ErrorCode::generic_error;
        }

        // What is known of a frame once its first two elements are read:
        // an error in a later element carries both, so the receiver knows
        // which frame failed and whether it may answer it.
        //
        struct FrameHead
        {
            MessageType type = MessageType::unknown;
            std::string message_id;  // Empty while it is not read
        };

        // The error of a frame with what is known of it.
        //
        OcppError error_in( const FrameHead& head, const std::string& description )
        {
            return OcppError( ErrorCode::protocol_error, description, head.message_id, head.type );
        }

        // The message type of the number of the first element.
        //
        MessageType message_type_of( const std::int64_t number )
        {
            switch ( number )
            {
                case call_type:
                    return MessageType::call;
                case call_result_type:
                    return MessageType::call_result;
                case call_error_type:
                    return MessageType::call_error;
                default:
                    return MessageType::unknown;
            }
        }

        // The message id of a frame, the second element. It must be text
        // of 1 to 36 characters.
        //
        std::string read_message_id( const nlohmann::json& element, const FrameHead& head )
        {
            if ( !element.is_string() )
            {
                throw error_in( head, "the message id must be text in quotes" );
            }
            std::string message_id = element.get<std::string>();
            const std::size_t length = domain::count_characters( message_id );
            if ( length == 0 || length > longest_message_id )
            {
                throw error_in( head, "the message id must have 1 to 36 characters" );
            }

            return message_id;
        }

        // An element of a frame that must be text: the action of a CALL or
        // the code and the description of a CALLERROR.
        //
        std::string read_text( const nlohmann::json& element, const std::string_view name, const FrameHead& head )
        {
            if ( !element.is_string() )
            {
                throw error_in( head, "the " + std::string( name ) + " must be text in quotes" );
            }

            return element.get<std::string>();
        }

        // An element of a frame that must be a JSON object: a payload or
        // the details of a CALLERROR.
        //
        nlohmann::json read_object( const nlohmann::json& element, const std::string_view name, const FrameHead& head )
        {
            if ( !element.is_object() )
            {
                throw error_in( head, "the " + std::string( name ) + " must be an object in { }" );
            }

            return element;
        }

        // Checks that a frame of a message type has the number of elements
        // of its kind.
        //
        void check_size( const nlohmann::json& frame, const std::size_t size, const FrameHead& head )
        {
            if ( frame.size() != size )
            {
                throw error_in(
                    head,
                    "a frame of message type " + frame[0].dump() + " must have " + std::to_string( size ) +
                        " elements" );
            }
        }

        // Writes a frame of each kind as a JSON array.
        //
        nlohmann::json to_json( const Call& call )
        {
            return nlohmann::json::array( { call_type, call.message_id, call.action, call.payload } );
        }

        nlohmann::json to_json( const CallResult& result )
        {
            return nlohmann::json::array( { call_result_type, result.message_id, result.payload } );
        }

        nlohmann::json to_json( const CallError& error )
        {
            return nlohmann::json::array( {
                call_error_type,
                error.message_id,
                error_code_name( error.code ),
                error.description,
                error.details,
            } );
        }

        // A payload that was never set is null; a frame always carries an
        // object, so null is written as {}.
        //
        nlohmann::json object_or_empty( const nlohmann::json& value )
        {
            return value.is_null() ? nlohmann::json::object() : value;
        }
    }  // namespace

    std::string_view error_code_name( const ErrorCode code )
    {
        for ( const auto& [known_code, name] : error_code_names )
        {
            if ( known_code == code )
            {
                return name;
            }
        }

        return "GenericError";
    }

    OcppError::OcppError(
        const ErrorCode code,
        const std::string& description,
        std::string message_id,
        const MessageType message_type )
        : std::runtime_error( description ), code_( code ), message_id_( std::move( message_id ) ),
          message_type_( message_type )
    {
    }

    ErrorCode OcppError::code() const
    {
        return code_;
    }

    const std::string& OcppError::message_id() const
    {
        return message_id_;
    }

    MessageType OcppError::message_type() const
    {
        return message_type_;
    }

    Frame read_frame( const std::string_view text )
    {
        // The parser of the JSON library refuses invalid UTF-8 too. Its
        // message is not passed on: it may quote the broken bytes.
        const nlohmann::json frame = nlohmann::json::parse( text, nullptr, false );
        if ( frame.is_discarded() )
        {
            throw OcppError( ErrorCode::formation_violation, "the frame is not valid JSON in UTF-8" );
        }
        if ( !frame.is_array() || frame.size() < 2 )
        {
            throw OcppError(
                ErrorCode::protocol_error, "a frame must be a list of a message type, a message id and more" );
        }
        if ( !frame[0].is_number_integer() )
        {
            throw OcppError( ErrorCode::protocol_error, "the message type must be the whole number 2, 3 or 4" );
        }

        FrameHead head;
        head.type = message_type_of( frame[0].get<std::int64_t>() );
        head.message_id = read_message_id( frame[1], head );
        switch ( head.type )
        {
            case MessageType::call:
                check_size( frame, call_size, head );

                return Call{
                    head.message_id,
                    read_text( frame[2], "action", head ),
                    read_object( frame[3], "payload", head ),
                };
            case MessageType::call_result:
                check_size( frame, call_result_size, head );

                return CallResult{ head.message_id, read_object( frame[2], "payload", head ) };
            case MessageType::call_error:
                check_size( frame, call_error_size, head );

                return CallError{
                    head.message_id,
                    error_code_from_name( read_text( frame[2], "error code", head ) ),
                    read_text( frame[3], "error description", head ),
                    read_object( frame[4], "error details", head ),
                };
            case MessageType::unknown:
                break;
        }

        throw error_in( head, "the message type must be the whole number 2, 3 or 4" );
    }

    std::string write_frame( const Frame& frame )
    {
        nlohmann::json array = std::visit(
            []( const auto& kind )
            {
                return to_json( kind );
            },
            frame );
        array.back() = object_or_empty( array.back() );

        // Text that is not valid UTF-8 is written with U+FFFD in place of
        // the broken bytes, so a frame is always valid JSON.
        return array.dump( -1, ' ', false, nlohmann::json::error_handler_t::replace );
    }

    CallError call_error_for( const OcppError& error )
    {
        const std::string message_id =
            error.message_id().empty() ? std::string( unknown_message_id ) : error.message_id();

        return CallError{ message_id, error.code(), error.what(), nlohmann::json::object() };
    }
}  // namespace ev_charging::ocpp
