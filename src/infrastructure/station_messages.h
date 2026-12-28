#pragma once

// The OCPP messages of the stations and the answers of the service. The
// WebSocket connection of a station gives each frame of the station here,
// and sends back the answer:
//
//   frame of the station
//      |
//      | IOcppProtocol::read_station_frame
//      v
//   EventCall ----> StationList::apply ----> IOcppProtocol::write_answer
//                   (state, connectors,       BootNotification: Accepted,
//                    last heartbeat)          currentTime, interval 10
//                                             Heartbeat: currentTime
//                                             StatusNotification: {}
//   RefusedFrame      -> its CALLERROR
//   AnswerFrame       -> no answer: the service sends no CALL yet
//   BrokenAnswerFrame -> no answer, a line of the log: OCPP-J answers
//                        only a CALL
//
// Every frame, in both directions, is a line of the log, and so is every
// change of the state of a station:
//
//   st-7f3a -> service: [2,"1","Heartbeat",{}]
//   service -> st-7f3a: [3,"1",{"currentTime":"2026-12-20T10:20:30Z"}]
//   station st-7f3a is online, was starting
//
// The frames of a station carry no token, so no token reaches the log.
// The log is written after the list of stations has let its mutex go.
//

#include "application/station_list.h"
#include "ocpp/protocol.h"

#include <optional>
#include <string>
#include <string_view>

namespace ev_charging::infrastructure
{
    // Writes a change of the state of a station to the log:
    // "station st-7f3a is offline, was online".
    //
    void log_state_change( const application::StateChange& change );

    // Answers the frames of the stations with one OCPP version. It keeps
    // no state of its own, so one object serves every connection at once.
    //
    class StationMessages
    {
    public:
        // Answers with the protocol and applies the events to the list of
        // stations. Both must outlive the object.
        //
        StationMessages( const ocpp::IOcppProtocol& protocol, application::StationList& stations );

        // Answers one frame of the station with the id: the text of the
        // CALLRESULT or the CALLERROR to send back, or nothing when the
        // frame needs no answer: a CALLRESULT or a CALLERROR of the
        // station, a broken one too, which is logged. A station that is
        // not in the list gets a CALLERROR. It never throws for the text
        // of the frame.
        //
        std::optional<std::string> answer( const std::string& station_id, std::string_view frame ) const;

    private:
        // The answer to a CALL of the station, read into an event.
        //
        std::string answer_event( const std::string& station_id, const ocpp::EventCall& call ) const;

        const ocpp::IOcppProtocol& protocol_;
        application::StationList& stations_;
    };
}  // namespace ev_charging::infrastructure
