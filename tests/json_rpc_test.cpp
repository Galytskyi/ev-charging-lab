// Tests the reading of one JSON-RPC 2.0 message and the replies with a
// result or an error: requests, notifications and responses are told
// apart by their id and their method, an id of 0 or of text is an id like
// any other, and every body that is not one message gets its own error
// code, with the id of the request when it could be read.
//

#include "http/json_rpc.h"

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <string>

namespace
{
    using ev_charging::http::JsonRpcError;
    using ev_charging::http::JsonRpcKind;
    using ev_charging::http::JsonRpcMessage;
    using ev_charging::http::read_json_rpc_message;
    using nlohmann::json;

    // The error the body gives; the body must give one.
    //
    JsonRpcError error_of( const std::string& body )
    {
        try
        {
            read_json_rpc_message( body );
        }
        catch ( const JsonRpcError& error )
        {
            return error;
        }

        ADD_FAILURE() << "no error for " << body;

        return JsonRpcError( 0, "" );
    }

    // A request has its id, its method and its params as compact JSON.
    //
    TEST( JsonRpc, ReadsARequest )
    {
        const JsonRpcMessage message =
            read_json_rpc_message( R"({ "jsonrpc": "2.0", "id": 7, "method": "ping", "params": { "a": [ 1, 2 ] } })" );

        EXPECT_EQ( message.kind, JsonRpcKind::request );
        EXPECT_EQ( message.id, "7" );
        EXPECT_EQ( message.method, "ping" );
        EXPECT_EQ( message.params, R"({"a":[1,2]})" );
    }

    // The id 0 is a request, not a notification; an id of text keeps its
    // quotes and its letters of any language; no params give empty
    // params.
    //
    TEST( JsonRpc, TakesTheIdZeroAndAnIdOfText )
    {
        const JsonRpcMessage zero = read_json_rpc_message( R"({"jsonrpc":"2.0","id":0,"method":"ping"})" );
        EXPECT_EQ( zero.kind, JsonRpcKind::request );
        EXPECT_EQ( zero.id, "0" );
        EXPECT_EQ( zero.params, "" );

        const JsonRpcMessage text = read_json_rpc_message( R"({"jsonrpc":"2.0","id":"Київ-é-🔌","method":"ping"})" );
        EXPECT_EQ( text.kind, JsonRpcKind::request );
        EXPECT_EQ( text.id, "\"Київ-é-🔌\"" );

        const JsonRpcMessage negative = read_json_rpc_message( R"({"jsonrpc":"2.0","id":-3,"method":"ping"})" );
        EXPECT_EQ( negative.id, "-3" );
    }

    // Text outside ASCII in the params comes out as the same UTF-8, not
    // as escapes.
    //
    TEST( JsonRpc, KeepsTextOutsideAsciiInTheParams )
    {
        const JsonRpcMessage message = read_json_rpc_message(
            R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"address":"вул. Хрещатик, Москва, Évry 🔌"}})" );

        EXPECT_EQ( json::parse( message.params )["address"], "вул. Хрещатик, Москва, Évry 🔌" );
        EXPECT_NE( message.params.find( "Хрещатик" ), std::string::npos );
    }

    // A message without an id is a notification; one with an id and a
    // result or an error, and no method, is a response.
    //
    TEST( JsonRpc, ReadsANotificationAndAResponse )
    {
        const JsonRpcMessage notification =
            read_json_rpc_message( R"({"jsonrpc":"2.0","method":"notifications/initialized"})" );
        EXPECT_EQ( notification.kind, JsonRpcKind::notification );
        EXPECT_EQ( notification.id, "" );
        EXPECT_EQ( notification.method, "notifications/initialized" );

        const JsonRpcMessage result = read_json_rpc_message( R"({"jsonrpc":"2.0","id":"s-1","result":{}})" );
        EXPECT_EQ( result.kind, JsonRpcKind::response );
        EXPECT_EQ( result.id, "\"s-1\"" );

        const JsonRpcMessage error =
            read_json_rpc_message( R"({"jsonrpc":"2.0","id":2,"error":{"code":-1,"message":"no"}})" );
        EXPECT_EQ( error.kind, JsonRpcKind::response );
    }

    // A body that is not valid UTF-8 or not valid JSON is a parse error
    // with the id null.
    //
    TEST( JsonRpc, RefusesABodyThatIsNotJsonWithAParseError )
    {
        for ( const std::string body : { "", "{", "not json", "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"\xFF\"}" } )
        {
            const JsonRpcError error = error_of( body );
            EXPECT_EQ( error.code(), -32700 ) << body;
            EXPECT_EQ( error.id(), "null" ) << body;
        }
    }

    // A batch, a value that is no object, and an object that breaks a rule
    // of a message are invalid requests.
    //
    TEST( JsonRpc, RefusesWhatIsNotOneMessageAsAnInvalidRequest )
    {
        for ( const std::string body :
              { R"([{"jsonrpc":"2.0","id":1,"method":"ping"}])",
                R"([])",
                R"("ping")",
                R"(7)",
                R"({"id":1,"method":"ping"})",
                R"({"jsonrpc":"1.0","id":1,"method":"ping"})",
                R"({"jsonrpc":2.0,"id":1,"method":"ping"})",
                R"({"jsonrpc":"2.0","id":1,"method":7})",
                R"({"jsonrpc":"2.0","id":1,"method":"ping","params":"text"})",
                R"({"jsonrpc":"2.0","id":1})",
                R"({"jsonrpc":"2.0","result":{}})" } )
        {
            EXPECT_EQ( error_of( body ).code(), -32600 ) << body;
        }
    }

    // An id that is null, a fraction, true or an object is refused with
    // the id null; an error after a good id carries that id.
    //
    TEST( JsonRpc, RefusesAnIdThatIsNotTextOrAWholeNumber )
    {
        for ( const std::string body :
              { R"({"jsonrpc":"2.0","id":null,"method":"ping"})",
                R"({"jsonrpc":"2.0","id":1.5,"method":"ping"})",
                R"({"jsonrpc":"2.0","id":true,"method":"ping"})",
                R"({"jsonrpc":"2.0","id":{},"method":"ping"})" } )
        {
            const JsonRpcError error = error_of( body );
            EXPECT_EQ( error.code(), -32600 ) << body;
            EXPECT_EQ( error.id(), "null" ) << body;
        }

        EXPECT_EQ( error_of( R"({"jsonrpc":"1.0","id":"a","method":"ping"})" ).id(), "\"a\"" );
        EXPECT_EQ( error_of( R"({"jsonrpc":"2.0","id":5,"method":["ping"]})" ).id(), "5" );
    }

    // The reply with a result is 200 JSON with the same id and the
    // result as given.
    //
    TEST( JsonRpc, RepliesWithTheResult )
    {
        const ev_charging::http::Reply reply =
            ev_charging::http::json_rpc_result_reply( "\"Київ\"", R"({"tools":[],"name":"Évry 🔌"})" );

        EXPECT_EQ( reply.status, 200 );
        EXPECT_EQ( reply.content_type, "application/json; charset=utf-8" );
        EXPECT_EQ( reply.body, R"({"jsonrpc":"2.0","id":"Київ","result":{"tools":[],"name":"Évry 🔌"}})" );
    }

    // The reply with an error is 200 JSON with the code, the message and
    // the id, null when it is not known.
    //
    TEST( JsonRpc, RepliesWithTheError )
    {
        const ev_charging::http::Reply reply =
            ev_charging::http::json_rpc_error_reply( JsonRpcError( -32601, "No method is named «ні».", "0" ) );

        EXPECT_EQ( reply.status, 200 );
        EXPECT_EQ( reply.content_type, "application/json; charset=utf-8" );
        EXPECT_EQ(
            reply.body, R"({"jsonrpc":"2.0","id":0,"error":{"code":-32601,"message":"No method is named «ні»."}})" );

        EXPECT_EQ(
            ev_charging::http::json_rpc_error_reply( "null", -32700, "The body is not valid JSON." ).body,
            R"({"jsonrpc":"2.0","id":null,"error":{"code":-32700,"message":"The body is not valid JSON."}})" );
    }
}  // namespace
