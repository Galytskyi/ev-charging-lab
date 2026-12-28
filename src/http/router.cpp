#include "http/router.h"

#include <exception>
#include <utility>

namespace ev_charging::http
{
    namespace
    {
        // The methods the router treats by name.
        //
        constexpr std::string_view get_method = "GET";
        constexpr std::string_view head_method = "HEAD";

        // The value of the header Allow: the methods the routes of a path
        // take, with HEAD after GET, since a HEAD request is answered by the
        // GET route. For example "GET, HEAD".
        //
        std::string allow_value( const std::vector<std::string>& methods )
        {
            std::string value;
            for ( const std::string& method : methods )
            {
                if ( !value.empty() )
                {
                    value += ", ";
                }
                value += method;
                if ( method == get_method )
                {
                    value += ", ";
                    value += head_method;
                }
            }

            return value;
        }

        // The handler of a route that needs no router, as every route
        // keeps it.
        //
        RouterHandler without_router( Handler handler )
        {
            return [handler = std::move( handler )]( const Request& request, const Router& )
            {
                return handler( request );
            };
        }

        // The request line as the log shows it: "GET /health".
        //
        std::string request_text( const Request& request )
        {
            return request.method + " " + request.path;
        }

        // The reply when a handler or a guard fails; the details are only
        // in the log.
        //
        Reply failure_reply()
        {
            return error_reply(
                status_internal_error,
                "internal_error",
                "The service failed to answer the request; the details are in its log." );
        }
    }  // namespace

    Router::Router( ErrorLog log_error ) : log_error_( std::move( log_error ) )
    {
    }

    void Router::add_route( const std::string_view method, const std::string_view path, Handler handler )
    {
        routes_.push_back(
            Route{ std::string( method ), std::string( path ), false, without_router( std::move( handler ) ) } );
    }

    void
    Router::add_route_with_router( const std::string_view method, const std::string_view path, RouterHandler handler )
    {
        routes_.push_back( Route{ std::string( method ), std::string( path ), false, std::move( handler ) } );
    }

    void Router::add_prefix_route( const std::string_view method, const std::string_view prefix, Handler handler )
    {
        routes_.push_back(
            Route{ std::string( method ), std::string( prefix ), true, without_router( std::move( handler ) ) } );
    }

    void Router::add_guard( const std::string_view prefix, Guard guard )
    {
        guards_.push_back( GuardOfPrefix{ std::string( prefix ), std::move( guard ) } );
    }

    bool Router::Route::takes( const std::string& request_path ) const
    {
        if ( is_prefix )
        {
            return request_path.compare( 0, path.size(), path ) == 0;
        }

        return request_path == path;
    }

    Reply Router::answer( const Request& request ) const
    {
        if ( std::optional<Reply> refused = refusal( request ) )
        {
            return std::move( *refused );
        }

        const std::string_view method = request.method == head_method ? get_method : std::string_view( request.method );

        // The methods of the routes that have the path, for the header
        // Allow when none of them is the method of the request.
        std::vector<std::string> methods_of_path;
        for ( const Route& route : routes_ )
        {
            if ( !route.takes( request.path ) )
            {
                continue;
            }

            if ( route.method == method )
            {
                return call( route, request );
            }
            methods_of_path.push_back( route.method );
        }

        if ( methods_of_path.empty() )
        {
            return error_reply( status_not_found, "route_not_found", "No route for the path " + request.path + "." );
        }

        Reply reply = error_reply(
            status_method_not_allowed,
            "method_not_allowed",
            "The path " + request.path + " does not take the method " + request.method + "." );
        reply.headers.emplace_back( "Allow", allow_value( methods_of_path ) );

        return reply;
    }

    Reply Router::call( const Route& route, const Request& request ) const
    {
        try
        {
            return route.handler( request, *this );
        }
        catch ( const std::exception& error )
        {
            log( request_text( request ) + " failed: " + error.what() );
        }
        catch ( ... )
        {
            log( request_text( request ) + " failed with an exception of an unknown type" );
        }

        return failure_reply();
    }

    std::optional<Reply> Router::refusal( const Request& request ) const
    {
        for ( const GuardOfPrefix& guard : guards_ )
        {
            if ( request.path.compare( 0, guard.prefix.size(), guard.prefix ) != 0 )
            {
                continue;
            }

            try
            {
                if ( std::optional<Reply> refused = guard.guard( request ) )
                {
                    return refused;
                }
            }
            catch ( const std::exception& error )
            {
                log( request_text( request ) + " failed in a guard: " + error.what() );
                return failure_reply();
            }
            catch ( ... )
            {
                log( request_text( request ) + " failed in a guard with an exception of an unknown type" );
                return failure_reply();
            }
        }

        return std::nullopt;
    }

    void Router::log( const std::string& message ) const
    {
        if ( !log_error_ )
        {
            return;
        }

        // A log that fails must not cost the client its reply.
        try
        {
            log_error_( message );
        }
        catch ( ... )
        {
        }
    }
}  // namespace ev_charging::http
