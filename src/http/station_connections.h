#pragma once

// The WebSocket connections of the stations. A station opens its
// connection with one request to the path of its id:
//
//   GET /stations/st-7f3a/connection
//   Upgrade: websocket
//   Sec-WebSocket-Protocol: ocpp1.6
//   Authorization: Basic <base64 of "st-7f3a:<token of the station>">
//
// The server checks the request before it switches protocols, and
// refuses it with a reply and the error body of the service:
//
//   401 unauthorized      no Basic credentials, a user name other than
//                         the id of the path, no station with the id, or
//                         another token; WWW-Authenticate names Basic
//   400 invalid_request   the request does not offer the subprotocol of
//                         the service
//
// A station that is not in the list is refused as a wrong token is, so a
// client without a token learns nothing about the ids. Otherwise the
// answer is 101 with the subprotocol repeated in Sec-WebSocket-Protocol,
// which the station needs to keep the connection. Every text message of
// the station then goes to answer, and the text answer gives goes back.
// A second connection of the same station replaces the first: the server
// closes the first one with code 1001 (going away). A station that no
// longer has a token, because the service stops it, loses its connection
// within a second: the server closes it with code 1000 (normal closure),
// which tells the station program to end rather than connect again.
//
// The checks are here; the server applies them to the connections of the
// HTTP library.
//

#include "http/replies.h"

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace ev_charging::http
{
    // The prefix and the end of the path of a station connection.
    //
    constexpr std::string_view station_connection_prefix = "/stations/";
    constexpr std::string_view station_connection_suffix = "/connection";

    // What the server needs to serve the station connections. Every
    // function may be called from several threads at once.
    //
    struct StationConnections
    {
        // The subprotocol the service speaks: "ocpp1.6".
        //
        std::string subprotocol;

        // The token of the station with the id, or nothing when no station
        // has the id or the service no longer accepts it. An open
        // connection asks it again every second.
        //
        std::function<std::optional<std::string>( const std::string& station_id )> station_token;

        // Answers one text message of the station with the id: the text to
        // send back, or nothing when the message needs no answer.
        //
        std::function<std::optional<std::string>( const std::string& station_id, const std::string& message )> answer;

        // Writes a line about a connection to the log: opened, refused,
        // replaced, closed. It never gets a token.
        //
        std::function<void( std::string_view line )> log;

        // The most stations the service runs at once. An open connection
        // keeps a worker thread of the server for as long as it lives, so
        // the server may start this many threads more than it has for the
        // other requests; without them a few dozen stations would take
        // every thread, and every other request would wait for ever. 0
        // adds no thread.
        //
        std::size_t most_stations = 0;
    };

    // The most characters of the id of a station in the path of its
    // connection. The service makes ids such as "st-7f3a"; the limit
    // leaves room for longer ones.
    //
    constexpr std::size_t station_id_max_length = 32;

    // The id of the station in a path /stations/{id}/connection, or nothing
    // for any other path. The id is the whole segment between the two
    // parts, of 1 to 32 characters, each a-z, 0-9 or "-". A path with any
    // other id is no station connection, so the id is checked before
    // anything writes it to the log: no control character, invalid UTF-8
    // or long text of a client reaches the log this way.
    //
    std::optional<std::string> station_id_of_connection_path( std::string_view path );

    // The user name and the password of HTTP Basic credentials.
    //
    struct BasicCredentials
    {
        std::string user;
        std::string password;
    };

    // Reads the value of the header Authorization with the scheme "Basic",
    // in any case: one or more spaces and the Base64 of "user:password".
    // The user name ends at the first colon; the password may hold more.
    // Gives nothing for another scheme, broken Base64 or text without a
    // colon.
    //
    std::optional<BasicCredentials> read_basic_credentials( std::string_view authorization );

    // True when the value of the header Sec-WebSocket-Protocol, a list
    // separated by commas, holds the subprotocol exactly.
    //
    bool offers_subprotocol( std::string_view protocols, std::string_view subprotocol );

    // Checks the request that opens the connection of the station with
    // the id: the value of its header Authorization and of its header
    // Sec-WebSocket-Protocol. Gives the reply that refuses it, as the top
    // of this file lists, or nothing to let the connection open. The
    // token is compared in a time that does not depend on where it
    // differs.
    //
    std::optional<Reply> refuse_station_connection(
        const StationConnections& connections,
        const std::string& station_id,
        std::string_view authorization,
        std::string_view protocols );
}  // namespace ev_charging::http
