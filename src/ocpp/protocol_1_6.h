#pragma once

// OCPP 1.6J behind the interface of the protocol: the messages
// BootNotification, Heartbeat and StatusNotification turned into the
// events of a station and back.
//
//   BootNotification    <-->  StationBooted
//                             vendor, model, serial number (of the
//                             charge point), firmware version
//   Heartbeat           <-->  StationHeartbeat
//   StatusNotification  <-->  ConnectorStateChanged
//                             connectorId, status, errorCode, info
//
// Another action is refused with NotImplemented.
//

#include "ocpp/protocol.h"

namespace ev_charging::ocpp
{
    // The protocol of OCPP 1.6J, the subprotocol "ocpp1.6". It keeps no
    // state, so one object may serve every connection at once.
    //
    class Ocpp16Protocol final : public IOcppProtocol
    {
    public:
        std::string_view subprotocol() const override;
        IncomingFrame read_station_frame( std::string_view text ) const override;
        std::string write_event( const std::string& message_id, const domain::StationEvent& event ) const override;
        std::string write_answer(
            const std::string& message_id,
            const domain::StationEvent& event,
            const ServiceAnswer& answer ) const override;
    };
}  // namespace ev_charging::ocpp
