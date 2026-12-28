#pragma once

// The replies of the service: what a route answers, before the server
// writes it to the connection, and the bodies of the replies.
//
// A body is JSON in UTF-8, built by a JSON library and never by joining
// strings, so any text in it, a quote or a letter of any language, comes
// out as valid JSON.
//

#include "application/station_list.h"
#include "domain/station_log_event.h"
#include "domain/station_profile.h"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ev_charging::http
{
    // The HTTP status codes the service answers with.
    //
    constexpr int status_ok = 200;                   // The request was done
    constexpr int status_accepted = 202;             // The work has started; GET follows how it goes
    constexpr int status_moved_permanently = 301;    // The resource is at the path of the header Location
    constexpr int status_bad_request = 400;          // The request breaks a rule of the service
    constexpr int status_unauthorized = 401;         // The request lacks the right token in the header Authorization
    constexpr int status_forbidden = 403;            // The service knows who asks, and does not let the request in
    constexpr int status_not_found = 404;            // No route has the path of the request
    constexpr int status_method_not_allowed = 405;   // The routes of the path do not take the method of the request
    constexpr int status_conflict = 409;             // The request does not fit what is there, such as a name in use
    constexpr int status_payload_too_large = 413;    // The body of the request is longer than the service reads
    constexpr int status_too_many_requests = 429;    // The request asks for more than a limit of the service allows
    constexpr int status_internal_error = 500;       // The service failed to answer; the details are in its log
    constexpr int status_service_unavailable = 503;  // A part the request needs cannot work now

    // The type of every JSON body the service sends.
    //
    constexpr std::string_view json_content_type = "application/json; charset=utf-8";

    // One header of a reply: its name and its value.
    //
    using Header = std::pair<std::string, std::string>;

    // The answer to one request. The server adds the header Server to every
    // reply, and Content-Type when there is a body.
    //
    struct Reply
    {
        int status = status_ok;       // The HTTP status code
        std::string content_type;     // The type of the body; empty when there is no body
        std::string body;             // The body: UTF-8 text, or the bytes of a file such as an image
        std::vector<Header> headers;  // Other headers the reply needs
    };

    // The reply of GET /health: 200 and {"status":"ok","version":"0.1.0"},
    // with the version of the product given.
    //
    Reply health_reply( std::string_view version );

    // The reply of GET /v1/station-profiles: 200 and every profile in the
    // order given, with the fields and the words of the profile files:
    //
    //   {"profiles":[{"id":"ac-7-type2","title":"...","current":"ac",
    //     "max_station_power_kw":7.4,"protocol":"ocpp1.6",
    //     "connectors":[{"id":1,"type":"type2","max_power_kw":7.4}]}]}
    //
    // A power that is a whole number is written without a fraction, 22 and
    // not 22.0, as the files write it.
    //
    Reply station_profiles_reply( const std::vector<domain::StationProfile>& profiles );

    // The reply of GET /v1/stations: 200 and every station in the order
    // given. The location is the place the station was started with, null
    // for a station without one, its address null when none was given;
    // the connectors have no session yet, so it is null;
    // last_heartbeat_at is null before the first heartbeat:
    //
    //   {"stations":[{"id":"st-7f3a","name":"station-01",
    //     "profile":"ac-22-type2","location":{"latitude":50.4501,
    //     "longitude":30.5234,"address":null},"state":"online",
    //     "last_heartbeat_at":"2026-12-20T10:25:00Z",
    //     "connectors":[{"id":1,"type":"type2","state":"available",
    //       "session":null}]}]}
    //
    Reply stations_reply( const std::vector<application::Station>& stations );

    // The reply of GET /v1/stations/{id}: 200 and the station, the same
    // object as in the list.
    //
    Reply station_reply( const application::Station& station );

    // The reply of GET /v1/stations/{id}/events: 200 and the events of
    // the station in the order given, the newest first. connector is null
    // for an event of the whole station, from is null for its start:
    //
    //   {"station_id":"st-7f3a","events":[{"time":"2026-12-20T10:20:31Z",
    //     "kind":"boot_notification","connector":null,"from":"starting",
    //     "to":"online"}]}
    //
    Reply station_events_reply( std::string_view station_id, const std::vector<domain::StationLogEvent>& events );

    // The reply of POST /v1/stations when the station is started: 202 and
    // the new station, as GET follows it from now on:
    //
    //   {"id":"st-7f3a","name":"station-01","state":"starting",
    //    "created_at":"2026-12-20T10:20:30Z"}
    //
    Reply station_started_reply( const application::Station& station );

    // The reply of DELETE /v1/stations/{id} when the stop has begun: 202
    // and the station, which leaves the list once its program has ended:
    //
    //   {"id":"st-7f3a","name":"station-01","state":"stopping"}
    //
    Reply station_stopping_reply( const application::Station& station );

    // The reply to a stop of a station that is stopping already: 409
    // station_busy, "The station st-7f3a is stopping already.".
    //
    Reply station_busy_reply( std::string_view station_id );

    // The reply to a station id that no station has: 404
    // station_not_found, "No station with id st-0000.".
    //
    Reply station_not_found_reply( std::string_view station_id );

    // The reply that sends the client to another path of the service: 301
    // with the header Location and no body. A browser asks for the new
    // path at once and remembers the move.
    //
    Reply redirect_reply( std::string_view location );

    // The reply of an error. Every error has the same body, so a client
    // reads them all in one way:
    //
    //   {"error":{"code":"route_not_found","message":"No route for the path /nope."}}
    //
    // code is a fixed word in snake_case that a program can compare;
    // message is a sentence for a person and may hold any text.
    //
    Reply error_reply( int status, std::string_view code, std::string_view message );
}  // namespace ev_charging::http
