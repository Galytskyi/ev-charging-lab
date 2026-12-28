#pragma once

// The frame of OCPP-J: how every OCPP message is carried as text over the
// WebSocket connection of a station. A frame is a JSON array whose first
// element is the message type:
//
//   CALL        [2, "<message id>", "<action>", {payload}]
//   CALLRESULT  [3, "<message id>", {payload}]
//   CALLERROR   [4, "<message id>", "<error code>", "<description>", {details}]
//
// A CALL asks, and the other side answers it with exactly one CALLRESULT
// or CALLERROR with the same message id. The message id is text, never a
// number. The payload is read by the messages of one OCPP version; the
// frame only checks that it is a JSON object.
//
// A frame that cannot be read gives an OcppError with the error code that
// the CALLERROR of the answer carries. Only a CALL is answered: a broken
// CALLRESULT or CALLERROR gets no answer, since its message id belongs to
// a CALL of the receiver, and a CALLERROR with that id would reach the
// other side as the answer to a CALL of its own.
//

#include <cstddef>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>

namespace ev_charging::ocpp
{
    // The longest message id, in characters, as OCPP-J allows.
    //
    constexpr std::size_t longest_message_id = 36;

    // The message id of a CALLERROR that answers a frame whose own id
    // could not be read: missing, not text, empty or too long. OCPP-J 1.6
    // does not say which id to use; "-1" is the one that OCPP-J 2.0.1
    // gives.
    //
    constexpr std::string_view unknown_message_id = "-1";

    // The error codes of a CALLERROR in OCPP-J 1.6. The words of the frame
    // are given by error_code_name; "Occurence" is the spelling of OCPP.
    //
    enum class ErrorCode
    {
        not_implemented,                 // NotImplemented: the action is not known
        not_supported,                   // NotSupported: the action is known but not supported
        internal_error,                  // InternalError: the receiver failed to handle the action
        protocol_error,                  // ProtocolError: the frame or the payload is incomplete
        security_error,                  // SecurityError: the sender may not do this
        formation_violation,             // FormationViolation: not valid JSON, or not the form of the payload
        property_constraint_violation,   // PropertyConstraintViolation: a field holds a value that is not allowed
        occurence_constraint_violation,  // OccurenceConstraintViolation: a field occurs too few or too many times
        type_constraint_violation,       // TypeConstraintViolation: a field has another type, or is too long
        generic_error                    // GenericError: any other error
    };

    // The word of an error code in a frame: "FormationViolation".
    //
    std::string_view error_code_name( ErrorCode code );

    // The message type of a frame, its first element. unknown when the
    // frame has no first element that is 2, 3 or 4.
    //
    enum class MessageType
    {
        call,         // 2: CALL
        call_result,  // 3: CALLRESULT
        call_error,   // 4: CALLERROR
        unknown       // Not read, or another number
    };

    // A message that asks the other side to do something.
    //
    struct Call
    {
        std::string message_id;  // 1 to 36 characters, new for every CALL of a side
        std::string action;      // "BootNotification", "Heartbeat" ...
        nlohmann::json payload;  // A JSON object, {} when empty
    };

    // The answer to a CALL that was carried out.
    //
    struct CallResult
    {
        std::string message_id;  // The id of the CALL it answers
        nlohmann::json payload;  // A JSON object; its fields depend on the action of the CALL
    };

    // The answer to a CALL that could not be read or carried out.
    //
    struct CallError
    {
        std::string message_id;                     // The id of the CALL it answers
        ErrorCode code = ErrorCode::generic_error;  // Why the CALL failed
        std::string description;                    // For a person, may be empty
        nlohmann::json details;                     // A JSON object, {} when empty
    };

    // Any frame.
    //
    using Frame = std::variant<Call, CallResult, CallError>;

    // A frame or a payload that breaks a rule of OCPP. what() is the
    // description for the CALLERROR, code() its error code, and
    // message_id() the id of the frame when it could be read, so the
    // CALLERROR answers the right CALL; otherwise it is empty.
    // message_type() is the type of the frame when it could be read, so
    // the receiver answers only a broken CALL; otherwise it is unknown.
    //
    class OcppError : public std::runtime_error
    {
    public:
        OcppError(
            ErrorCode code,
            const std::string& description,
            std::string message_id = {},
            MessageType message_type = MessageType::unknown );

        ErrorCode code() const;
        const std::string& message_id() const;
        MessageType message_type() const;

    private:
        ErrorCode code_;
        std::string message_id_;
        MessageType message_type_;
    };

    // Reads the text of one frame. The text must be valid UTF-8 JSON: an
    // array of the form of its message type, with a message id of 1 to 36
    // characters and a payload that is an object. Throws OcppError:
    //
    //   FormationViolation   the text is not valid JSON or not UTF-8
    //   ProtocolError        not an array, an unknown message type, too few
    //                        or too many elements, an element of another
    //                        type, a message id that is empty or too long
    //
    // An error after the message type carries the type, and an error
    // after the message id carries the id too.
    //
    // The error code of a CALLERROR that OCPP does not know is read as
    // GenericError, so the answer is not lost.
    //
    Frame read_frame( std::string_view text );

    // Writes a frame as one line of JSON text, without spaces, ready to be
    // sent: [2,"19223201","Heartbeat",{}].
    //
    std::string write_frame( const Frame& frame );

    // The CALLERROR that answers a frame refused with an error: its code,
    // its description, the id of the frame, or unknown_message_id when
    // the error has none, and empty details.
    //
    CallError call_error_for( const OcppError& error );
}  // namespace ev_charging::ocpp
