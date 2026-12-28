// Tests the replies the router makes by itself: 404 for a path no route
// has, 405 for a method the routes of a path do not take, and 500 when a
// handler throws, all with the one error body of the service; that a
// HEAD request goes to the GET route; that a guard of a prefix sees
// the requests under it first; and that a route may send requests of its
// own through the router.
//

#include "http/replies.h"
#include "http/router.h"

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
    using ev_charging::http::Reply;
    using ev_charging::http::Request;
    using ev_charging::http::Router;

    // The type of every JSON body.
    //
    constexpr std::string_view json_type = "application/json; charset=utf-8";

    // A router with one route, GET /health, that answers 200 with the body
    // "alive".
    //
    Router router_with_health()
    {
        Router router;
        router.add_route(
            "GET",
            "/health",
            []( const Request& )
            {
                Reply reply;
                reply.content_type = "text/plain";
                reply.body = "alive";

                return reply;
            } );

        return router;
    }

    // A path no route has: 404 with the code route_not_found and the path
    // in the message.
    //
    TEST( Router, AnswersAnUnknownPathWithTheErrorBody )
    {
        const Reply reply = router_with_health().answer( Request{ "GET", "/nope", "" } );

        EXPECT_EQ( reply.status, 404 );
        EXPECT_EQ( reply.content_type, json_type );
        EXPECT_EQ( reply.body, R"({"error":{"code":"route_not_found","message":"No route for the path /nope."}})" );
    }

    // The path is quoted in the message with its letters, whatever the
    // language, and a character outside the Basic Multilingual Plane.
    //
    TEST( Router, KeepsTheLettersOfAnUnknownPath )
    {
        const std::string path = "/Київ/Подъезд/Crème/🔌";
        const Reply reply = router_with_health().answer( Request{ "GET", path, "" } );

        const nlohmann::json body = nlohmann::json::parse( reply.body );
        EXPECT_EQ( body["error"]["message"], "No route for the path " + path + "." );
    }

    // A path that is not valid UTF-8 still gives a body of valid JSON: the
    // broken byte becomes U+FFFD.
    //
    TEST( Router, GivesValidJsonForAPathThatIsNotUtf8 )
    {
        const Reply reply = router_with_health().answer( Request{ "GET", "/\xFF", "" } );

        EXPECT_EQ( reply.status, 404 );
        const nlohmann::json body = nlohmann::json::parse( reply.body );
        EXPECT_EQ( body["error"]["message"], "No route for the path /\xEF\xBF\xBD." );
    }

    // A known path with a method its routes do not take: 405, and the
    // header Allow lists the methods they take.
    //
    TEST( Router, AnswersAnotherMethodOfAKnownPathWith405 )
    {
        const Reply reply = router_with_health().answer( Request{ "POST", "/health", "" } );

        EXPECT_EQ( reply.status, 405 );
        EXPECT_EQ(
            reply.body,
            R"({"error":{"code":"method_not_allowed","message":"The path /health does not take the method POST."}})" );
        ASSERT_EQ( reply.headers.size(), 1U );
        EXPECT_EQ( reply.headers[0].first, "Allow" );
        EXPECT_EQ( reply.headers[0].second, "GET, HEAD" );
    }

    // A HEAD request is answered by the GET route of its path.
    //
    TEST( Router, AnswersHeadWithTheGetRoute )
    {
        const Reply reply = router_with_health().answer( Request{ "HEAD", "/health", "" } );

        EXPECT_EQ( reply.status, 200 );
        EXPECT_EQ( reply.body, "alive" );
    }

    // A prefix route takes every path that starts with its prefix, and its
    // handler sees the whole path; a path without the full prefix is
    // another path.
    //
    TEST( Router, AnswersEveryPathOfAPrefixRoute )
    {
        Router router;
        router.add_prefix_route(
            "GET",
            "/ui/",
            []( const Request& request )
            {
                Reply reply;
                reply.content_type = "text/plain";
                reply.body = request.path;

                return reply;
            } );

        EXPECT_EQ( router.answer( Request{ "GET", "/ui/", "" } ).body, "/ui/" );
        EXPECT_EQ( router.answer( Request{ "GET", "/ui/Київ/🔌.css", "" } ).body, "/ui/Київ/🔌.css" );
        EXPECT_EQ( router.answer( Request{ "HEAD", "/ui/app.js", "" } ).body, "/ui/app.js" );
        EXPECT_EQ( router.answer( Request{ "GET", "/ui", "" } ).status, 404 );
        EXPECT_EQ( router.answer( Request{ "GET", "/uix/app.js", "" } ).status, 404 );

        const Reply post = router.answer( Request{ "POST", "/ui/app.js", "" } );
        EXPECT_EQ( post.status, 405 );
        ASSERT_EQ( post.headers.size(), 1U );
        EXPECT_EQ( post.headers[0].second, "GET, HEAD" );
    }

    // A handler that throws gives 500 internal_error. What the exception
    // says goes to the log and not to the client.
    //
    TEST( Router, AnswersAFailedHandlerWith500AndLogsTheDetails )
    {
        std::vector<std::string> log;
        Router router(
            [&log]( const std::string_view message )
            {
                log.emplace_back( message );
            } );
        router.add_route(
            "GET",
            "/fail",
            []( const Request& ) -> Reply
            {
                throw std::runtime_error( "the details of the failure" );
            } );

        const Reply reply = router.answer( Request{ "GET", "/fail", "" } );

        EXPECT_EQ( reply.status, 500 );
        EXPECT_EQ( reply.content_type, json_type );
        const nlohmann::json body = nlohmann::json::parse( reply.body );
        EXPECT_EQ( body["error"]["code"], "internal_error" );
        EXPECT_EQ( reply.body.find( "the details of the failure" ), std::string::npos );

        ASSERT_EQ( log.size(), 1U );
        EXPECT_EQ( log[0], "GET /fail failed: the details of the failure" );
    }

    // An exception that is not a std::exception is caught as well.
    //
    TEST( Router, AnswersAHandlerThatThrowsAnythingWith500 )
    {
        Router router;
        router.add_route(
            "GET",
            "/fail",
            []( const Request& ) -> Reply
            {
                throw 42;
            } );

        const Reply reply = router.answer( Request{ "GET", "/fail", "" } );

        EXPECT_EQ( reply.status, 500 );
    }

    // A guard sees every request under its prefix before the route, a path
    // no route has and any method too, and its reply refuses the request;
    // a request it lets go on reaches its route, and paths outside the
    // prefix never reach the guard.
    //
    TEST( Router, AsksTheGuardOfAPrefixBeforeTheRoute )
    {
        std::vector<std::string> guarded_paths;
        Router router = router_with_health();
        router.add_route(
            "GET",
            "/v1/open",
            []( const Request& )
            {
                Reply reply;
                reply.content_type = "text/plain";
                reply.body = "open";

                return reply;
            } );
        router.add_guard(
            "/v1/",
            [&guarded_paths]( const Request& request ) -> std::optional<Reply>
            {
                guarded_paths.push_back( request.path );
                if ( request.authorization == "let me in" )
                {
                    return std::nullopt;
                }

                return ev_charging::http::error_reply( 401, "unauthorized", "No." );
            } );

        EXPECT_EQ( router.answer( Request{ "GET", "/v1/open", "" } ).status, 401 );
        EXPECT_EQ( router.answer( Request{ "GET", "/v1/nope", "" } ).status, 401 );
        EXPECT_EQ( router.answer( Request{ "POST", "/v1/open", "" } ).status, 401 );
        EXPECT_EQ( router.answer( Request{ "GET", "/v1/open", "let me in" } ).body, "open" );
        EXPECT_EQ( router.answer( Request{ "GET", "/health", "" } ).body, "alive" );

        const std::vector<std::string> expected = { "/v1/open", "/v1/nope", "/v1/open", "/v1/open" };
        EXPECT_EQ( guarded_paths, expected );
    }

    // A guard that throws gives 500 internal_error, like a handler.
    //
    TEST( Router, AnswersAFailedGuardWith500 )
    {
        Router router = router_with_health();
        router.add_guard(
            "/",
            []( const Request& ) -> std::optional<Reply>
            {
                throw std::runtime_error( "guard failed" );
            } );

        const Reply reply = router.answer( Request{ "GET", "/health", "" } );
        EXPECT_EQ( reply.status, 500 );
        EXPECT_EQ( reply.body.find( "guard failed" ), std::string::npos );
    }

    // A route with the router sends a request of its own through the
    // router that answers it, also after the router was moved, and the
    // request passes the guards like any other.
    //
    TEST( Router, GivesARouteTheRouterThatAnswers )
    {
        Router router = router_with_health();
        router.add_guard(
            "/health",
            []( const Request& request ) -> std::optional<Reply>
            {
                if ( request.authorization == "let me in" )
                {
                    return std::nullopt;
                }

                return ev_charging::http::error_reply( 401, "unauthorized", "No." );
            } );
        router.add_route_with_router(
            "GET",
            "/again",
            []( const Request& request, const Router& routes )
            {
                return routes.answer( Request{ "GET", "/health", request.authorization } );
            } );
        const Router moved = std::move( router );

        EXPECT_EQ( moved.answer( Request{ "GET", "/again", "let me in" } ).body, "alive" );
        EXPECT_EQ( moved.answer( Request{ "GET", "/again", "" } ).status, 401 );
    }
}  // namespace
