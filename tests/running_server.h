#pragma once

// A server of the service for the tests that send it real requests: it
// takes a free port of this computer and answers on a thread of its own
// while the object lives.
//

#include "application/start_station.h"
#include "application/station_list.h"
#include "application/station_runtime.h"
#include "application/stop_station.h"
#include "composition/service.h"
#include "http/server.h"
#include "infrastructure/system_random.h"

#include <cstdint>
#include <httplib.h>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace ev_charging::test_support
{
    // A station runtime that starts nothing: every start fails, as with a
    // station program that cannot be started.
    //
    class NoStationRuntime final : public application::IStationRuntime
    {
    public:
        void start( const application::StationToStart& ) override
        {
            throw application::StationRuntimeError( "the tests start no station program" );
        }

        void stop( std::string_view ) override
        {
        }
    };

    // The stop of a program alone for a StationStarter: the thread of the
    // stops of the stopper ends it, as in the service. The stopper must
    // outlive what it gives.
    //
    inline application::ProgramStop program_stop_of( application::StationStopper& stopper )
    {
        return [&stopper]( const std::string& station_id )
        {
            stopper.stop_program( station_id );
        };
    }

    // The use cases that start and stop a station, for the tests that need
    // the routes of the service but start no station through them: with
    // no profile, every start is refused, and the runtime would fail
    // anyway; a stop takes the station out of the list at once, as no
    // program has to end.
    //
    struct NoStationStarter
    {
        explicit NoStationStarter( application::StationList& stations )
            : stopper( stations, runtime, nullptr ),
              starter( stations, {}, runtime, random, program_stop_of( stopper ) )
        {
        }

        NoStationRuntime runtime;
        infrastructure::SystemRandom random;
        application::StationStopper stopper;  // Uses the runtime, so it is made after it
        application::StationStarter starter;  // Uses the three above, so it is made after them
    };

    // A server on a free port of local_address that answers on a thread of
    // its own while the object lives.
    //
    class RunningServer
    {
    public:
        explicit RunningServer( http::Router router ) : server_( std::move( router ), composition::server_name() )
        {
            start();
        }

        // A server that also serves the station connections given.
        //
        RunningServer( http::Router router, http::StationConnections connections )
            : server_( std::move( router ), composition::server_name() )
        {
            server_.serve_station_connections( std::move( connections ) );
            start();
        }

        ~RunningServer()
        {
            server_.stop();
            listener_.join();
        }

        RunningServer( const RunningServer& ) = delete;
        RunningServer& operator=( const RunningServer& ) = delete;

        // True when the server took a port.
        //
        bool bound() const
        {
            return bound_;
        }

        // The port the server took.
        //
        std::uint16_t port() const
        {
            return server_.port();
        }

        // The URL of the connection of the station with the id:
        // "ws://127.0.0.1:<port>/stations/<id>/connection".
        //
        std::string station_url( const std::string& station_id ) const
        {
            return "ws://" + std::string( http::local_address ) + ":" + std::to_string( server_.port() ) +
                   std::string( http::station_connection_prefix ) + station_id +
                   std::string( http::station_connection_suffix );
        }

        // Sends a request with the method to the path and gives the reply;
        // a reply that did not come is an empty result. The path goes out
        // exactly as written, percent-encoded by the test where needed, and
        // with "." and ".." kept, as curl --path-as-is sends it. A value of
        // authorization that is not empty goes in the header Authorization,
        // and a body that is not empty goes as the body, of the type JSON.
        //
        httplib::Result send(
            const std::string& method,
            const std::string& path,
            const std::string& authorization = "",
            const std::string& body = "" ) const
        {
            httplib::Client client( std::string( http::local_address ), server_.port() );
            client.set_path_encode( false );
            httplib::Request request;
            request.method = method;
            request.path = path;
            if ( !authorization.empty() )
            {
                request.set_header( "Authorization", authorization );
            }
            if ( !body.empty() )
            {
                request.set_header( "Content-Type", "application/json" );
                request.body = body;
            }

            return client.send( request );
        }

    private:
        // Takes a free port and starts to answer on a thread of its own.
        //
        void start()
        {
            bound_ = server_.bind( http::local_address, 0 );
            listener_ = std::thread(
                [this]()
                {
                    server_.listen();
                } );
        }

        http::Server server_;
        bool bound_ = false;
        std::thread listener_;
    };
}  // namespace ev_charging::test_support
