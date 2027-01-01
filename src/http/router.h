#pragma once

// The router of the service: it finds the route of a request by its method
// and its path and asks the handler of that route for the reply.
//
//   Request (method, path) --> Router --> handler of the route --> Reply
//
// A path is compared as a whole and exactly: "/health" is one route, and
// "/health/" or "/Health" are other paths. A route added with
// add_prefix_route takes instead every path that starts with its prefix:
// the prefix "/ui/" takes "/ui/", "/ui/app.js" and "/ui/a/b.css". A HEAD
// request is answered by the GET route of its path; the server then sends
// the headers alone.
//
// A guard keeps a group of paths: every request whose path starts with the
// prefix of the guard goes to the guard first, also when no route has the
// path, and the guard may refuse it with a reply of its own. The guard of
// "/v1/" refuses a request without the administrator token, so a client
// without it learns nothing about the routes there.
//
// The router answers by itself, with the error body every error has, when
// no route fits:
//
//   404 route_not_found      no route has the path of the request
//   405 method_not_allowed   the routes of the path take other methods;
//                            the header Allow lists them
//   500 internal_error       the handler or a guard threw an exception;
//                            what it said goes only to the log, never to
//                            the client
//
// So answer never throws, and every request gets a reply.
//

#include "http/replies.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ev_charging::http
{
    // One request as the router sees it.
    //
    // Every field has an initializer, so a request may be written with its
    // first fields only, such as Request{ "GET", "/health", "" }: the rest
    // stay empty, and GCC does not warn about them
    // (-Wmissing-field-initializers).
    //
    struct Request
    {
        std::string method{};  // "GET", "POST" ..., in capital letters as the client sent it
        std::string path{};    // The path without the query, percent-decoded: UTF-8 bytes as the client sent them
        std::string authorization{};  // The value of the header Authorization; empty when there is none
        std::string body{};           // The body as the client sent it; empty when there is none

        // The value of the header Origin, which a browser adds to the
        // requests of a web page; empty when there is none.
        //
        std::string origin{};

        // The value of the header MCP-Protocol-Version, the version of
        // MCP a client of the MCP endpoint speaks; empty when there is
        // none.
        //
        std::string mcp_protocol_version{};
    };

    class Router;

    // Builds the reply of one route to a request. It may throw; the router
    // turns an exception into a 500 reply.
    //
    using Handler = std::function<Reply( const Request& request )>;

    // Builds the reply of a route that sends requests of its own through
    // the router, such as a tool of the MCP endpoint that calls a route of
    // /v1/: it gets the router that answers the request, so its requests
    // pass the same guards and routes as those of any client. It may throw
    // as a Handler may.
    //
    using RouterHandler = std::function<Reply( const Request& request, const Router& router )>;

    // Looks at a request before its route does. Gives the reply that
    // refuses the request, or nothing to let it go on to its route.
    //
    using Guard = std::function<std::optional<Reply>( const Request& request )>;

    // Writes a message about a failure to the log of the service.
    //
    using ErrorLog = std::function<void( std::string_view message )>;

    // The routes of the service. Fill it with add_route before the server
    // starts; answer may then be called from several threads at once.
    //
    class Router
    {
    public:
        // Makes a router without routes. log_error receives the details of
        // every failure of a handler; an empty one writes them nowhere.
        //
        explicit Router( ErrorLog log_error = nullptr );

        // Adds a route: requests with this method and this path go to the
        // handler.
        //
        void add_route( std::string_view method, std::string_view path, Handler handler );

        // Adds a route whose handler gets the router too, to send requests
        // of its own through it.
        //
        void add_route_with_router( std::string_view method, std::string_view path, RouterHandler handler );

        // Adds a route for a group of paths: requests with this method and
        // a path that starts with the prefix go to the handler, which finds
        // the rest of the path in the request.
        //
        void add_prefix_route( std::string_view method, std::string_view prefix, Handler handler );

        // Adds a guard for every path that starts with the prefix, whatever
        // the method. Guards run in the order they were added, before the
        // router looks for the route.
        //
        void add_guard( std::string_view prefix, Guard guard );

        // Gives the reply to a request. It never throws.
        //
        Reply answer( const Request& request ) const;

    private:
        // One route: the method and the path it answers, and its handler.
        //
        struct Route
        {
            std::string method;
            std::string path;  // The whole path, or the prefix of the paths when is_prefix is true
            bool is_prefix;    // True for a route of add_prefix_route
            RouterHandler handler;

            // True when the route takes the path of a request.
            //
            bool takes( const std::string& request_path ) const;
        };

        // A guard and the prefix of the paths it keeps.
        //
        struct GuardOfPrefix
        {
            std::string prefix;
            Guard guard;
        };

        // Calls the handler of the route, and gives the 500 reply when it
        // throws.
        //
        Reply call( const Route& route, const Request& request ) const;

        // Asks every guard of the path of the request; gives the reply of
        // the first one that refuses it, the 500 reply when a guard throws,
        // or nothing when every guard lets it go on.
        //
        std::optional<Reply> refusal( const Request& request ) const;

        // Writes the message to the log, if there is one.
        //
        void log( const std::string& message ) const;

        std::vector<Route> routes_;
        std::vector<GuardOfPrefix> guards_;
        ErrorLog log_error_;
    };
}  // namespace ev_charging::http
