#pragma once

// The connection of the station to the service and the OCPP messages on
// it, as a real charger does them:
//
//   Station                                            Service
//      |  GET /stations/st-7f3a/connection (WebSocket)    |
//      |  Sec-WebSocket-Protocol: ocpp1.6                 |
//      |  Authorization: Basic <st-7f3a:token>            |
//      |------------------------------------------------->|
//      |<----------------------------- 101, ocpp1.6       |
//      |  BootNotification {vendor, model, firmware}      |
//      |------------------------------------------------->|
//      |<----- {status, currentTime, interval}            |
//      |  Accepted: StatusNotification Available          |
//      |            for each connector of the profile     |
//      |  Pending or Rejected: BootNotification again     |
//      |            after interval seconds                |
//      |  Heartbeat every interval seconds                |
//      |------------------------------------------------->|
//      |<----- {currentTime}                              |
//
// A connection that does not open, or is lost, is made again after 5
// seconds, and the station boots again on it, as a charger does after a
// break of its network. Only a close with code 1000 (normal closure) ends
// the station: the service closes so when it stops the station, and the
// program then ends with code 0 by itself.
//
// Every frame, in both directions, is a line of the output of the station:
//
//   2026-12-20T10:20:30Z INFO st-7f3a -> service: [2,"1","BootNotification",{...}]
//   2026-12-20T10:20:30Z INFO service -> st-7f3a: [3,"1",{"status":"Accepted",...}]
//
// The token is sent only in the request that opens the connection, never
// written to the output.
//

#include "station_settings.h"
#include "stop_request.h"

namespace ev_charging::station
{
    // The maker of every simulated station, chargePointVendor of its
    // BootNotification. The model is the id of its profile, the firmware
    // version the version of the product.
    //
    constexpr std::string_view station_vendor = "EV Charging Lab";

    // Runs the station with its settings until a stop is asked for or the
    // service closes the connection with code 1000, and gives the exit
    // code: exit_success, or exit_settings_error when the
    // profile cannot be written in the messages of its protocol, for
    // example an id longer than the model of OCPP 1.6 holds.
    //
    int run_station( const StationSettings& settings, const StopRequest& stop );
}  // namespace ev_charging::station
