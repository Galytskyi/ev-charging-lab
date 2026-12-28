#pragma once

// The HTTP server of the service. It listens on a port, of every network
// interface for the service, and hands each request to the router; the
// reply of the router goes back to the client with the header Server,
// which names the service and its version, for example
// "Server: EVChargingLab/0.1.0".
//
//   client --> Server --> Router --> Reply --> Server --> client
//
// A station opens its WebSocket connection through the same server: the
// server checks the request that opens it, and then gives each message of
// the station to the station connections and sends back their answer.
//
//   station --> Server --> StationConnections::answer --> Server --> station
//
// The server works in steps: bind takes the port, listen answers requests
// on the calling thread until stop is called from another thread, and the
// destructor frees the port if it is still held. The HTTP library stays
// inside the server: this header does not include it, so no other module
// sees it.
//

#include "http/router.h"
#include "http/station_connections.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace ev_charging::http
{
    // The address the service listens on: every network interface of the
    // host, so the service is reached by any of its addresses.
    //
    constexpr std::string_view listen_address = "0.0.0.0";

    // The address of this computer alone, which nothing outside it
    // reaches; the tests listen on it.
    //
    constexpr std::string_view local_address = "127.0.0.1";

    class Server
    {
    public:
        // Makes a server that answers through the router. server_name is
        // the value of the header Server in every reply.
        //
        Server( Router router, const std::string& server_name );
        ~Server();

        Server( const Server& ) = delete;
        Server& operator=( const Server& ) = delete;

        // Serves the WebSocket connections of the stations at
        // /stations/{id}/connection with what connections gives, with a
        // worker thread for each of most_stations open at once on top of
        // the threads for the other requests. Call it once, before listen.
        // Without it a station connection is answered as a path no route
        // has.
        //
        void serve_station_connections( StationConnections connections );

        // Takes the port on the address: listen_address for the service,
        // local_address for a test. Port 0 takes a free port that the
        // system picks; port() tells which. Returns false when the port
        // cannot be taken, most often because another program listens on
        // it. Call it once.
        //
        bool bind( std::string_view address, std::uint16_t port );

        // The port the server took, or 0 before bind.
        //
        std::uint16_t port() const;

        // Answers requests until stop is called, then closes the port and
        // returns true. A stop that came before listen makes it return
        // true at once. Returns false when the server fails to wait for
        // connections, or when bind did not take a port.
        //
        bool listen();

        // Asks the server to stop. It may be called from any thread, at any
        // time and more than once; listen returns soon after.
        //
        void stop();

    private:
        // The server of the HTTP library and what it needs.
        //
        struct Library;

        std::unique_ptr<Library> library_;
    };
}  // namespace ev_charging::http
