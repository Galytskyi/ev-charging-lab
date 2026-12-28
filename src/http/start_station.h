#pragma once

// The HTTP side of POST /v1/stations: the body of the request, read into
// the name, the profile and the place of the new station, and the reply to
// what the use case "start a station" did.
//
//   {"name":"station-01","profile":"ac-22-type2",
//    "location":{"latitude":50.4501,"longitude":30.5234,"address":"Київ"}}
//      |  read_start_station_body
//      v
//   application::StationStarter::start
//      |  start_station_reply
//      v
//   202 the station, "starting"     400 invalid_request
//   404 profile_not_found           409 station_name_taken
//   429 station_limit_reached       503 station_runtime_unavailable
//
// The reply comes at once; the service does not wait for the station.
//

#include "application/start_station.h"
#include "domain/station_location.h"
#include "http/replies.h"

#include <stdexcept>
#include <string>
#include <string_view>

namespace ev_charging::http
{
    // What the body of POST /v1/stations asks for.
    //
    struct StartStationBody
    {
        std::string name;                  // The name of the new station, not checked yet
        std::string profile;               // The profile id; the default profile when the body names none
        domain::StationLocation location;  // The place on the map, not checked yet
    };

    // A body that cannot be read. what() is the message of the 400 reply,
    // a sentence for a person.
    //
    class BodyError : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    // Reads the body of POST /v1/stations: a JSON object in UTF-8 with the
    // text field "name", the text field "profile" when it is there, and
    // the object "location" with the numbers "latitude" and "longitude"
    // and, when it is there, the text "address". Other fields are not
    // read. Throws BodyError when the body is not valid UTF-8, which is
    // checked first, not a JSON object, or a field is missing or of
    // another type.
    //
    StartStationBody read_start_station_body( std::string_view body );

    // The reply to the outcome of a start, for the body that asked for it:
    // 202 with the new station, or the error of the first check that
    // failed. For a runtime that failed the reply says only that the
    // details are in the log of the service.
    //
    Reply start_station_reply( const application::StartOutcome& outcome, const StartStationBody& body );

    // The reply to a body that cannot be read: 400 invalid_request with the
    // message of the error.
    //
    Reply invalid_body_reply( const BodyError& error );
}  // namespace ev_charging::http
