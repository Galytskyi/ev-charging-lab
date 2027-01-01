// Tests the MCP endpoint at POST /mcp against a real server of the
// service: each method answers as MCP says, every JSON-RPC error comes
// with HTTP 200, a notification gets 202 without a body, and the token,
// the header Origin and the header MCP-Protocol-Version are checked
// before any message is read.
//
//   test --> POST /mcp {"jsonrpc":"2.0","id":1,"method":"initialize",...}
//                 --> 200 {"jsonrpc":"2.0","id":1,"result":{...}}
//

#include "application/language_settings.h"
#include "application/station_list.h"
#include "composition/service.h"
#include "http/json_rpc.h"
#include "infrastructure/system_clock.h"
#include "running_server.h"

#include <filesystem>
#include <gtest/gtest.h>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    using ev_charging::test_support::RunningServer;
    using nlohmann::json;

    // The administrator token of the tests.
    //
    const std::string admin_token = "test-admin-token";  // evc: not a secret

    // The headers of one request to the endpoint; an empty value is not
    // sent.
    //
    struct McpHeaders
    {
        std::string authorization = "Bearer " + admin_token;
        std::string origin;
        std::string protocol_version;
    };

    // The service with no station, on a free port.
    //
    class McpTransportTest : public testing::Test
    {
    protected:
        // Sends the request with the method to /mcp with the headers and
        // the body, and gives the reply; a reply that did not come fails
        // the test.
        //
        httplib::Result
        send( const std::string& method, const std::string& body, const McpHeaders& headers = McpHeaders() ) const
        {
            httplib::Client client( std::string( ev_charging::http::local_address ), server.port() );
            httplib::Request request;
            request.method = method;
            request.path = "/mcp";
            request.set_header( "Accept", "application/json, text/event-stream" );
            if ( !headers.authorization.empty() )
            {
                request.set_header( "Authorization", headers.authorization );
            }
            if ( !headers.origin.empty() )
            {
                request.set_header( "Origin", headers.origin );
            }
            if ( !headers.protocol_version.empty() )
            {
                request.set_header( "MCP-Protocol-Version", headers.protocol_version );
            }
            if ( !body.empty() )
            {
                request.set_header( "Content-Type", "application/json" );
                request.body = body;
            }

            httplib::Result reply = client.send( request );
            EXPECT_TRUE( reply ) << method << " /mcp " << body;

            return reply;
        }

        // Posts the message with the token and gives the body of the
        // reply as JSON. A JSON-RPC reply is always 200 with a JSON body.
        //
        json call( const std::string& message ) const
        {
            const httplib::Result reply = send( "POST", message );
            if ( !reply )
            {
                return json();
            }
            EXPECT_EQ( reply->status, 200 ) << message << ": " << reply->body;
            EXPECT_EQ( reply->get_header_value( "Content-Type" ), "application/json; charset=utf-8" );

            return json::parse( reply->body );
        }

        // The code of the JSON-RPC error the message gets.
        //
        int error_code_of( const std::string& message ) const
        {
            const json reply = call( message );
            EXPECT_TRUE( reply.contains( "error" ) ) << message << ": " << reply.dump();

            return reply.contains( "error" ) ? reply["error"].value( "code", 0 ) : 0;
        }

        ev_charging::infrastructure::SystemClock clock;
        ev_charging::application::StationList stations{ clock };
        ev_charging::test_support::NoStationStarter no_starter{ stations };
        ev_charging::application::LanguageSettings languages{ std::vector<std::string>() };
        RunningServer server{ ev_charging::composition::build_router(
            std::filesystem::path(),
            admin_token,
            {},
            stations,
            no_starter.starter,
            no_starter.stopper,
            languages ) };
    };

    // initialize answers the version the client asks for when the service
    // speaks it, the tools as the one capability, and the name of the
    // server with the version of the product.
    //
    TEST_F( McpTransportTest, AnswersInitializeWithTheVersionAndTheServer )
    {
        ASSERT_TRUE( server.bound() );

        EXPECT_EQ(
            call( R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-11-25",)"
                  R"("capabilities":{},"clientInfo":{"name":"curl","version":"1"}}})" ),
            json(
                { { "jsonrpc", "2.0" },
                  { "id", 1 },
                  { "result",
                    { { "protocolVersion", "2025-11-25" },
                      { "capabilities", { { "tools", json::object() } } },
                      { "serverInfo",
                        { { "name", "ev-charging-lab" }, { "version", EVC_EXPECTED_VERSION } } } } } } ) );

        // The result keeps the order of MCP: the version first.
        const httplib::Result reply = send(
            "POST", R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18"}})" );
        ASSERT_TRUE( reply );
        EXPECT_EQ(
            reply->body,
            R"({"jsonrpc":"2.0","id":1,"result":{"protocolVersion":"2025-06-18","capabilities":{"tools":{}},)"
            R"("serverInfo":{"name":"ev-charging-lab","version":")" EVC_EXPECTED_VERSION R"("}}})" );
    }

    // A version the service does not speak, older or newer, gets the
    // newest one it speaks: also 2025-03-26, whose batches the service
    // refuses. Without a version the params are wrong.
    //
    TEST_F( McpTransportTest, AnswersAnotherVersionWithTheNewestAndNeedsTheVersion )
    {
        ASSERT_TRUE( server.bound() );

        for ( const std::string version : { "2024-11-05", "2025-03-26", "2026-07-28", "1.0", "" } )
        {
            EXPECT_EQ(
                call(
                    R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":")" + version +
                    R"("}})" )["result"]["protocolVersion"],
                "2025-11-25" )
                << version;
        }

        EXPECT_EQ( error_code_of( R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{}})" ), -32602 );
        EXPECT_EQ( error_code_of( R"({"jsonrpc":"2.0","id":1,"method":"initialize"})" ), -32602 );
        EXPECT_EQ(
            error_code_of( R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":20251125}})" ),
            -32602 );
    }

    // notifications/initialized, any other notification and a response of
    // the client get 202 without a body.
    //
    TEST_F( McpTransportTest, TakesNotificationsAndResponsesWith202AndNoBody )
    {
        ASSERT_TRUE( server.bound() );

        for ( const std::string message :
              { R"({"jsonrpc":"2.0","method":"notifications/initialized"})",
                R"({"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":1}})",
                R"({"jsonrpc":"2.0","method":"nope"})",
                R"({"jsonrpc":"2.0","id":"s-1","result":{}})" } )
        {
            const httplib::Result reply = send( "POST", message );
            ASSERT_TRUE( reply );
            EXPECT_EQ( reply->status, 202 ) << message;
            EXPECT_EQ( reply->body, "" ) << message;
        }
    }

    // ping answers an empty result with the id of the request: a whole
    // number, 0 too, or text in any language.
    //
    TEST_F( McpTransportTest, AnswersPingWithAnEmptyResultAndTheSameId )
    {
        ASSERT_TRUE( server.bound() );

        EXPECT_EQ(
            call( R"({"jsonrpc":"2.0","id":5,"method":"ping"})" ),
            json::parse( R"({"jsonrpc":"2.0","id":5,"result":{}})" ) );
        EXPECT_EQ(
            call( R"({"jsonrpc":"2.0","id":0,"method":"ping","params":{}})" ),
            json::parse( R"({"jsonrpc":"2.0","id":0,"result":{}})" ) );
        EXPECT_EQ( call( R"({"jsonrpc":"2.0","id":"пінг-é-🔌","method":"ping"})" )["id"], "пінг-é-🔌" );
    }

    // The service of these tests has no tool: tools/list gives none, also
    // with a cursor.
    //
    TEST_F( McpTransportTest, ListsNoToolWhenThereIsNone )
    {
        ASSERT_TRUE( server.bound() );

        EXPECT_EQ(
            call( R"({"jsonrpc":"2.0","id":3,"method":"tools/list"})" ),
            json::parse( R"({"jsonrpc":"2.0","id":3,"result":{"tools":[]}})" ) );
        EXPECT_EQ(
            call( R"({"jsonrpc":"2.0","id":4,"method":"tools/list","params":{"cursor":"x"}})" )["result"],
            json::parse( R"({"tools":[]})" ) );
    }

    // tools/call needs the name of a tool, and no tool of the service of
    // these tests has a name; the name in the message keeps its letters
    // of any language.
    //
    TEST_F( McpTransportTest, CallsNoToolWhenThereIsNone )
    {
        ASSERT_TRUE( server.bound() );

        const json reply = call(
            R"({"jsonrpc":"2.0","id":6,"method":"tools/call","params":{"name":"станція-Évry-🔌","arguments":{}}})" );
        EXPECT_EQ(
            reply,
            json::parse(
                R"({"jsonrpc":"2.0","id":6,"error":{"code":-32602,"message":"No tool is named станція-Évry-🔌."}})" ) );

        EXPECT_EQ( error_code_of( R"({"jsonrpc":"2.0","id":7,"method":"tools/call","params":{}})" ), -32602 );
        EXPECT_EQ( error_code_of( R"({"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":1}})" ), -32602 );
    }

    // Every JSON-RPC error comes with 200: a broken body, a batch, a
    // message that breaks a rule, an unknown method and params that are no
    // object.
    //
    TEST_F( McpTransportTest, AnswersEveryJsonRpcErrorWith200 )
    {
        ASSERT_TRUE( server.bound() );

        EXPECT_EQ(
            call( R"({"jsonrpc":"2.0","id":2,"method":"nope"})" ),
            json::parse( R"({"jsonrpc":"2.0","id":2,"error":{"code":-32601,"message":"No method is named nope."}})" ) );

        const json broken = call( "{\"jsonrpc\":\"2.0\",\"id\":1," );
        EXPECT_EQ( broken["error"]["code"], -32700 );
        EXPECT_TRUE( broken["id"].is_null() );
        EXPECT_EQ( error_code_of( "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"\xC0\"}" ), -32700 );

        EXPECT_EQ( error_code_of( R"([{"jsonrpc":"2.0","id":1,"method":"ping"}])" ), -32600 );
        EXPECT_EQ( error_code_of( R"({"jsonrpc":"2.0","id":null,"method":"ping"})" ), -32600 );
        EXPECT_EQ( error_code_of( R"({"id":1,"method":"ping"})" ), -32600 );

        EXPECT_EQ( error_code_of( R"({"jsonrpc":"2.0","id":1,"method":"ping","params":[1]})" ), -32602 );
        EXPECT_EQ( error_code_of( R"({"jsonrpc":"2.0","id":1,"method":"tools/list","params":[]})" ), -32602 );
    }

    // A failure of a method is -32603 with a fixed message; what it said
    // goes to the log alone.
    //
    TEST( McpJsonRpc, AnswersAFailureWithAnInternalErrorAndLogsTheDetails )
    {
        std::vector<std::string> log;
        const ev_charging::http::Reply reply = ev_charging::http::answer_json_rpc(
            R"({"jsonrpc":"2.0","id":9,"method":"tools/call"})",
            []( const ev_charging::http::JsonRpcMessage& ) -> std::string
            {
                throw std::runtime_error( "the disk is full" );
            },
            [&log]( const std::string_view line )
            {
                log.emplace_back( line );
            } );

        EXPECT_EQ( reply.status, 200 );
        EXPECT_EQ(
            json::parse( reply.body ),
            json::parse(
                R"({"jsonrpc":"2.0","id":9,"error":{"code":-32603,"message":"The service failed to answer the request."}})" ) );
        ASSERT_EQ( log.size(), 1u );
        EXPECT_NE( log[0].find( "the disk is full" ), std::string::npos );
        EXPECT_EQ( reply.body.find( "disk" ), std::string::npos );
    }

    // Without the token, with another scheme or with another token, POST
    // and GET are 401 with the error body of the API, before the body is
    // read.
    //
    TEST_F( McpTransportTest, RefusesARequestWithoutTheTokenWith401 )
    {
        ASSERT_TRUE( server.bound() );

        const std::string ping = R"({"jsonrpc":"2.0","id":1,"method":"ping"})";
        for ( const std::string& authorization :
              { std::string(), std::string( "Bearer other" ), "Basic " + admin_token } )
        {
            McpHeaders headers;
            headers.authorization = authorization;
            for ( const std::string method : { "POST", "GET" } )
            {
                const httplib::Result reply = send( method, method == "POST" ? ping : "", headers );
                ASSERT_TRUE( reply );
                EXPECT_EQ( reply->status, 401 ) << method << " " << authorization;
                EXPECT_EQ( reply->get_header_value( "WWW-Authenticate" ), "Bearer" );
                EXPECT_EQ( json::parse( reply->body )["error"]["code"], "unauthorized" );
            }
        }

        McpHeaders without_token;
        without_token.authorization.clear();
        const httplib::Result broken = send( "POST", "not json", without_token );
        ASSERT_TRUE( broken );
        EXPECT_EQ( broken->status, 401 );
    }

    // GET /mcp, also with the token, is 405 with the methods the path
    // takes; the service opens no stream.
    //
    TEST_F( McpTransportTest, AnswersGetWith405 )
    {
        ASSERT_TRUE( server.bound() );

        const httplib::Result reply = send( "GET", "" );
        ASSERT_TRUE( reply );
        EXPECT_EQ( reply->status, 405 );
        EXPECT_EQ( reply->get_header_value( "Allow" ), "POST" );
        EXPECT_EQ( json::parse( reply->body )["error"]["code"], "method_not_allowed" );
    }

    // A request with the header Origin, which a web page sends, is 403
    // after the token is checked.
    //
    TEST_F( McpTransportTest, RefusesARequestWithTheHeaderOriginWith403 )
    {
        ASSERT_TRUE( server.bound() );

        const std::string ping = R"({"jsonrpc":"2.0","id":1,"method":"ping"})";
        for ( const std::string origin : { "http://evil.example", "http://127.0.0.1:8080", "null" } )
        {
            McpHeaders headers;
            headers.origin = origin;
            const httplib::Result reply = send( "POST", ping, headers );
            ASSERT_TRUE( reply );
            EXPECT_EQ( reply->status, 403 ) << origin;
            EXPECT_EQ( json::parse( reply->body )["error"]["code"], "origin_not_allowed" );

            headers.authorization.clear();
            const httplib::Result without_token = send( "POST", ping, headers );
            ASSERT_TRUE( without_token );
            EXPECT_EQ( without_token->status, 401 ) << origin;
        }
    }

    // The header MCP-Protocol-Version may name a version the service
    // speaks; another one, older or newer, is 400 with the error body of
    // the API, so a client of a newer version can go on with initialize.
    //
    TEST_F( McpTransportTest, ChecksTheHeaderOfTheProtocolVersion )
    {
        ASSERT_TRUE( server.bound() );

        const std::string ping = R"({"jsonrpc":"2.0","id":1,"method":"ping"})";
        for ( const std::string version : { "2025-11-25", "2025-06-18" } )
        {
            McpHeaders headers;
            headers.protocol_version = version;
            const httplib::Result reply = send( "POST", ping, headers );
            ASSERT_TRUE( reply );
            EXPECT_EQ( reply->status, 200 ) << version;
        }

        McpHeaders older;
        older.protocol_version = "2025-03-26";
        const httplib::Result older_reply = send( "POST", ping, older );
        ASSERT_TRUE( older_reply );
        EXPECT_EQ( older_reply->status, 400 );

        McpHeaders newer;
        newer.protocol_version = "2026-07-28";
        const httplib::Result reply = send( "POST", ping, newer );
        ASSERT_TRUE( reply );
        EXPECT_EQ( reply->status, 400 );
        EXPECT_EQ(
            json::parse( reply->body ),
            json::parse(
                R"({"error":{"code":"invalid_request","message":"The MCP protocol version 2026-07-28 is not spoken; )"
                R"(the service speaks 2025-11-25 and 2025-06-18."}})" ) );
    }
}  // namespace
