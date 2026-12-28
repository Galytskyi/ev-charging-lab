#pragma once

// The protocol of one OCPP version, behind one interface, so the station
// connections of the service and the station program do not depend on the
// version. The subprotocol of the WebSocket connection picks the
// implementation: "ocpp1.6" is OCPP 1.6J; OCPP 2.0.1 takes the same place
// later.
//
//   Service side                           Station side
//
//   frame text from the station            event of the station
//        |                                      |
//        | read_station_frame                   | write_event
//        v                                      v
//   EventCall (id, event)                  frame text of a CALL
//   RefusedFrame (CALLERROR to send)
//   AnswerFrame (an answer to the service)
//   BrokenAnswerFrame (no answer: only to log)
//        |
//        | write_answer (id, event, ServiceAnswer)
//        v
//   frame text of the CALLRESULT
//

#include "domain/station_events.h"
#include "ocpp/frame.h"
#include "ocpp/utc_time.h"

#include <string>
#include <string_view>
#include <variant>

namespace ev_charging::ocpp
{
    // Whether the service lets a booted station in.
    //
    enum class BootAnswer
    {
        accepted,  // The station may send its other messages
        pending,   // The station boots again after the interval
        rejected   // The station boots again after the interval
    };

    // What the service answers to an event: its time, and for a boot the
    // decision and the interval. Only the fields of the event are used.
    //
    struct ServiceAnswer
    {
        UtcTime current_time;                    // The time of the service, for a boot and a heartbeat
        BootAnswer boot = BootAnswer::accepted;  // For a boot
        int heartbeat_interval_seconds = 0;      // For a boot: how often to send a heartbeat, or to boot again
    };

    // A CALL of the station, read into an event.
    //
    struct EventCall
    {
        std::string message_id;      // The id that the answer must carry
        domain::StationEvent event;  // What the station said
    };

    // A frame of the station that was refused. answer is the text of the
    // CALLERROR to send back; code and description are in it too, apart
    // for the log.
    //
    struct RefusedFrame
    {
        ErrorCode code = ErrorCode::generic_error;
        std::string description;
        std::string answer;
    };

    // A CALLRESULT or CALLERROR of the station: an answer to a CALL of the
    // service. The service sends no CALL yet, so it is only logged.
    //
    struct AnswerFrame
    {
        std::string message_id;
    };

    // A CALLRESULT or CALLERROR of the station that breaks a rule of the
    // frame. OCPP-J answers only a CALL: a CALLERROR with the id of this
    // frame would reach the station as the answer to a CALL of its own.
    // So it gets no answer and is only logged.
    //
    struct BrokenAnswerFrame
    {
        std::string message_id;  // Empty when it could not be read
        ErrorCode code = ErrorCode::generic_error;
        std::string description;
    };

    // What a frame of a station turned out to be.
    //
    using IncomingFrame = std::variant<EventCall, RefusedFrame, AnswerFrame, BrokenAnswerFrame>;

    // The protocol of one OCPP version: the frames of a station read into
    // events, and the events and the answers of the service written as
    // frames.
    //
    class IOcppProtocol
    {
    public:
        virtual ~IOcppProtocol() = default;

        // The name of the WebSocket subprotocol of the version: "ocpp1.6".
        //
        virtual std::string_view subprotocol() const = 0;

        // Reads a frame that a station sent. Never throws for the text of
        // the frame: a frame that breaks a rule, or names an action that
        // the version does not read, gives a RefusedFrame; a CALLRESULT or
        // CALLERROR that breaks a rule gives a BrokenAnswerFrame.
        //
        virtual IncomingFrame read_station_frame( std::string_view text ) const = 0;

        // Writes the CALL that tells the service an event. Throws
        // OcppError when the message id or a field of the event breaks a
        // rule of the version.
        //
        virtual std::string write_event( const std::string& message_id, const domain::StationEvent& event ) const = 0;

        // Writes the CALLRESULT that answers the CALL of an event, with the
        // message id of that CALL. Throws OcppError as write_event does.
        //
        virtual std::string write_answer(
            const std::string& message_id,
            const domain::StationEvent& event,
            const ServiceAnswer& answer ) const = 0;
    };
}  // namespace ev_charging::ocpp
