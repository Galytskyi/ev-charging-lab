// The HTTP server on top of cpp-httplib, the HTTP library of the service.
//
// The library calls one handler for every request, before its own routing,
// on one of its worker threads. That handler turns the request of the
// library into the request of the router, asks the router for the reply
// and writes the reply into the response of the library, so every request
// goes through the router. Even an unknown path is answered by the router,
// with the error body of the service.
//
// The library reads the body of a request only after that handler, so a
// request of a method that carries a body (POST, PUT, PATCH, DELETE) goes
// on instead to one route of the library for each such method, which takes
// every path and asks the router the same way, with the body read.
//
// The library reads at most 64 KiB of a body, before the router checks a
// token or finds a route, so no client can make the service hold more in
// memory for one request. A longer body is not read: the library answers
// 413, and the error handler gives that reply the error body of the
// service.
//
// The one exception is the request that opens the WebSocket connection of
// a station. The same handler checks it; a refused one gets its reply
// there, and an accepted one goes on to the WebSocket route of the
// library, which answers 101 with the subprotocol and calls
// serve_station on its worker thread for as long as the connection lives.
// So the pool of worker threads of the library, which grows on demand to
// a few dozen threads, may grow by one more thread for each station the
// service may run; the other requests keep the threads they had.
//

#include "http/server.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <exception>
#include <httplib.h>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ev_charging::http
{
    namespace
    {
        // Lets the listening socket take its port only when no other socket
        // holds it, so a port that is taken is an error and not a port
        // shared in silence. The library calls this for the socket before
        // it binds it.
        //
        void take_the_port_alone( const socket_t socket )
        {
#ifdef _WIN32
            // On Windows SO_REUSEADDR, which the library sets by default,
            // lets a second program take a port that is in use;
            // SO_EXCLUSIVEADDRUSE refuses the port to anyone else instead.
            httplib::set_socket_opt( socket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, 1 );
#else
            // On Linux the library sets SO_REUSEPORT by default, which lets
            // two programs listen on the same port. SO_REUSEADDR does not;
            // it only lets the service take its port again at once after a
            // restart, while the connections of the last run still close.
            httplib::set_socket_opt( socket, SOL_SOCKET, SO_REUSEADDR, 1 );
#endif
        }

        // The request of the library as the router sees it. The headers
        // Authorization, Origin and MCP-Protocol-Version are the only
        // headers the routes need; their names are compared without
        // regard to case by the library. The body is passed as it came;
        // the route reads it.
        //
        Request to_request( const httplib::Request& request )
        {
            return Request{
                request.method,
                request.path,
                request.get_header_value( "Authorization" ),
                request.body,
                request.get_header_value( "Origin" ),
                request.get_header_value( "MCP-Protocol-Version" ) };
        }

        // True for a request of a method that carries a body, which the
        // library reads only after the handler that runs before its
        // routing.
        //
        bool carries_body( const httplib::Request& request )
        {
            return request.method == "POST" || request.method == "PUT" || request.method == "PATCH" ||
                   request.method == "DELETE";
        }

        // The most bytes of a request body the library reads: 64 KiB.
        //
        constexpr std::size_t body_max_bytes = 64 * 1024;

        // The pattern of a route of the library that takes every path.
        //
        constexpr const char* every_path = ".*";

        // Every value of a header that may come more than once, joined by
        // commas into one list, as HTTP allows.
        //
        std::string joined_header_values( const httplib::Request& request, const std::string& name )
        {
            std::string values;
            const std::size_t count = request.get_header_value_count( name );
            for ( std::size_t place = 0; place < count; ++place )
            {
                if ( place > 0 )
                {
                    values += ',';
                }
                values += request.get_header_value( name, "", place );
            }

            return values;
        }

        // The pattern of the library for the path of a station connection;
        // ":id" is one segment of the path.
        //
        const std::string station_connection_pattern =
            std::string( station_connection_prefix ) + ":id" + std::string( station_connection_suffix );

        // How often a connection that waits for a message looks whether a
        // newer connection of its station replaced it, whether the station
        // is still accepted, or the server stops.
        //
        constexpr std::chrono::seconds connection_check_interval{ 1 };

        // Writes the reply of the router into the response of the library.
        //
        void write_reply( const Reply& reply, httplib::Response& response )
        {
            response.status = reply.status;
            for ( const Header& header : reply.headers )
            {
                response.set_header( header.first, header.second );
            }

            if ( !reply.content_type.empty() )
            {
                response.set_content( reply.body, reply.content_type );
            }
        }
    }  // namespace

    struct Server::Library
    {
        httplib::Server server;
        Router router;
        std::uint16_t port = 0;                     // The port bind took; 0 before it
        std::atomic<bool> stop_requested{ false };  // True once stop was called

        // The station connections, once serve_station_connections gave
        // them.
        //
        std::optional<StationConnections> stations;

        // The open connection of each station, by its id: the flag that
        // tells it a newer connection replaced it. The mutex guards the
        // map alone; nothing else is done under it.
        //
        std::mutex links_mutex;
        std::map<std::string, std::shared_ptr<std::atomic<bool>>> links;

        // Writes a line about a station connection to the log, if there
        // is one.
        //
        void log( const std::string& line ) const
        {
            if ( stations->log )
            {
                stations->log( line );
            }
        }

        // True while the service accepts the station with the id: it has
        // a token. A station that is stopping, or has left the list, has
        // none.
        //
        bool still_accepted( const std::string& station_id ) const
        {
            if ( !stations->station_token )
            {
                return false;
            }

            const std::optional<std::string> token = stations->station_token( station_id );

            return token && !token->empty();
        }

        // Answers the request with the router, or lets the request that
        // opens an accepted station connection go on to the WebSocket
        // route of the library.
        //
        httplib::Server::HandlerResponse pre_route( const httplib::Request& request, httplib::Response& response )
        {
            // The same check of an upgrade as the library makes, so the
            // two agree on which requests open a WebSocket connection.
            const std::optional<std::string> station_id = stations && httplib::detail::is_websocket_upgrade( request )
                                                              ? station_id_of_connection_path( request.path )
                                                              : std::nullopt;
            if ( !station_id )
            {
                if ( carries_body( request ) )
                {
                    return httplib::Server::HandlerResponse::Unhandled;
                }

                write_reply( router.answer( to_request( request ) ), response );

                return httplib::Server::HandlerResponse::Handled;
            }

            const std::optional<Reply> refusal = refuse_station_connection(
                *stations,
                *station_id,
                request.get_header_value( "Authorization" ),
                joined_header_values( request, "Sec-WebSocket-Protocol" ) );
            if ( !refusal )
            {
                return httplib::Server::HandlerResponse::Unhandled;
            }

            log( "the connection of station " + *station_id + " is refused with " + std::to_string( refusal->status ) );
            write_reply( *refusal, response );

            return httplib::Server::HandlerResponse::Handled;
        }

        // Serves the open connection of a station on the worker thread of
        // the library until the station closes it, a newer connection of
        // the station replaces it, the service no longer accepts the
        // station, or the server stops. Each text message goes to the
        // station connections, and their answer goes back.
        //
        void serve_station( const std::string& station_id, httplib::ws::WebSocket& socket )
        {
            const auto replaced = std::make_shared<std::atomic<bool>>( false );
            bool replaces_another = false;
            {
                const std::lock_guard<std::mutex> lock( links_mutex );
                std::shared_ptr<std::atomic<bool>>& current = links[station_id];
                if ( current )
                {
                    *current = true;
                    replaces_another = true;
                }
                current = replaced;
            }
            log( "station " + station_id + " connected" +
                 ( replaces_another ? "; the new connection replaces the earlier one" : "" ) );

            // A read that waits ends every interval, so the connection sees
            // soon that it was replaced.
            socket.set_read_timeout( connection_check_interval );
            std::string message;
            while ( !stop_requested )
            {
                const httplib::ws::ReadResult result = socket.read( message );
                if ( *replaced )
                {
                    socket.close( httplib::ws::CloseStatus::GoingAway, "replaced by a new connection" );
                    break;
                }
                if ( !still_accepted( station_id ) )
                {
                    // The service stops the station: the close with 1000
                    // asks its program to end, and the program does not
                    // connect again.
                    log( "the connection of station " + station_id + " is closed: the station is stopped" );
                    socket.close( httplib::ws::CloseStatus::Normal, "the station is stopped" );
                    break;
                }
                if ( result == httplib::ws::Timeout )
                {
                    continue;
                }
                if ( result == httplib::ws::Fail )
                {
                    break;
                }
                if ( result == httplib::ws::Binary )
                {
                    // OCPP-J sends every message as text.
                    socket.close( httplib::ws::CloseStatus::UnsupportedData, "messages are text" );
                    break;
                }

                std::optional<std::string> answer;
                try
                {
                    answer = stations->answer( station_id, message );
                }
                catch ( const std::exception& error )
                {
                    // A failure of the service, not of the station: the
                    // station connects again and starts afresh.
                    log( "the answer to station " + station_id + " failed: " + error.what() );
                    socket.close( httplib::ws::CloseStatus::InternalError, "the service failed" );
                    break;
                }
                if ( answer && !socket.send( *answer ) )
                {
                    break;
                }
            }

            {
                const std::lock_guard<std::mutex> lock( links_mutex );
                const auto link = links.find( station_id );
                if ( link != links.end() && link->second == replaced )
                {
                    links.erase( link );
                }
            }
            log( "the connection of station " + station_id + " is closed" );
        }
    };

    Server::Server( Router router, const std::string& server_name ) : library_( std::make_unique<Library>() )
    {
        library_->router = std::move( router );

        Library& library = *library_;
        library.server.set_socket_options( take_the_port_alone );
        library.server.set_default_headers( httplib::Headers{ { "Server", server_name } } );
        library.server.set_payload_max_length( body_max_bytes );

        // The library sets 413 itself, with no body, when a body is longer
        // than it reads; the error handler gives that reply the error body
        // of the service. Every other error reply comes from the router
        // with its body already and is left as it is.
        library.server.set_error_handler(
            []( const httplib::Request&, httplib::Response& response )
            {
                if ( response.status != status_payload_too_large )
                {
                    return httplib::Server::HandlerResponse::Unhandled;
                }

                write_reply(
                    error_reply(
                        status_payload_too_large,
                        "request_too_large",
                        "The body of the request is longer than 64 KiB." ),
                    response );

                return httplib::Server::HandlerResponse::Handled;
            } );
        library.server.set_pre_routing_handler(
            [&library]( const httplib::Request& request, httplib::Response& response )
            {
                return library.pre_route( request, response );
            } );

        // The requests with a body come here once the library has read it.
        const httplib::Server::Handler answer_with_body =
            [&library]( const httplib::Request& request, httplib::Response& response )
        {
            write_reply( library.router.answer( to_request( request ) ), response );
        };
        library.server.Post( every_path, answer_with_body );
        library.server.Put( every_path, answer_with_body );
        library.server.Patch( every_path, answer_with_body );
        library.server.Delete( every_path, answer_with_body );

        // The router catches what its handlers throw, so only a failure of
        // the server itself, such as a lack of memory, comes here. The
        // client still gets the error body of a 500 reply.
        library.server.set_exception_handler(
            []( const httplib::Request&, httplib::Response& response, const std::exception_ptr& )
            {
                write_reply(
                    error_reply( status_internal_error, "internal_error", "The service failed to answer the request." ),
                    response );
            } );
    }

    // The library closes the port, if it is still open, when its server
    // ends.
    //
    Server::~Server() = default;

    void Server::serve_station_connections( StationConnections connections )
    {
        Library& library = *library_;
        library.stations = std::move( connections );

        // The pool the library would make, with room for one more thread
        // for each station; a thread above the usual count ends after a
        // few seconds without work.
        const std::size_t most_stations = library.stations->most_stations;
        library.server.new_task_queue = [most_stations]()
        {
            return new httplib::ThreadPool(
                CPPHTTPLIB_THREAD_POOL_COUNT, CPPHTTPLIB_THREAD_POOL_MAX_COUNT + most_stations );
        };

        library.server.WebSocket(
            station_connection_pattern,
            [&library]( const httplib::Request& request, httplib::ws::WebSocket& socket )
            {
                library.serve_station( request.path_params.at( "id" ), socket );
            },
            [&library]( const std::vector<std::string>& )
            {
                // The check before the upgrade made sure the station
                // offers it.
                return library.stations->subprotocol;
            } );
    }

    bool Server::bind( const std::string_view address, const std::uint16_t port )
    {
        const std::string host( address );
        if ( port == 0 )
        {
            const int taken_port = library_->server.bind_to_any_port( host );
            if ( taken_port <= 0 )
            {
                return false;
            }

            library_->port = static_cast<std::uint16_t>( taken_port );

            return true;
        }

        if ( !library_->server.bind_to_port( host, port ) )
        {
            return false;
        }

        library_->port = port;

        return true;
    }

    std::uint16_t Server::port() const
    {
        return library_->port;
    }

    bool Server::listen()
    {
        if ( library_->stop_requested )
        {
            return true;
        }

        // The library returns false also when stop closed the port before
        // it began to wait for connections; that is a stop all the same.
        const bool stopped = library_->server.listen_after_bind();

        return stopped || library_->stop_requested;
    }

    void Server::stop()
    {
        library_->stop_requested = true;
        library_->server.stop();
    }
}  // namespace ev_charging::http
