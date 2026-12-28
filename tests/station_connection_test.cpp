// Tests the WebSocket connections of the stations: the path, the Basic
// credentials and the subprotocol are read and checked before the
// connection opens, and a server with real connections opens one only for
// the right id, token and subprotocol, repeats the subprotocol, passes
// the messages of the station to the service and back, lets a second
// connection of the station replace the first, and keeps answering other
// requests while many stations are connected.
//

#include "http/station_connections.h"
#include "running_server.h"

#include <chrono>
#include <cstddef>
#include <gtest/gtest.h>
#include <httplib.h>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace
{
    using ev_charging::http::offers_subprotocol;
    using ev_charging::http::read_basic_credentials;
    using ev_charging::http::refuse_station_connection;
    using ev_charging::http::station_id_of_connection_path;
    using ev_charging::http::StationConnections;
    using ev_charging::test_support::RunningServer;

    // The station of the tests, and its token.
    //
    const std::string station_id = "st-7f3a";
    const std::string station_token = "test-station-token";  // evc: not a secret

    // The Basic credentials of the station, "st-7f3a:test-station-token"
    // in Base64.
    //
    const std::string station_basic = "Basic c3QtN2YzYTp0ZXN0LXN0YXRpb24tdG9rZW4=";

    // Station connections that know the station of the tests and answer
    // every message with its text after the id of the station.
    //
    StationConnections echo_connections()
    {
        StationConnections connections;
        connections.subprotocol = "ocpp1.6";
        connections.station_token = []( const std::string& id ) -> std::optional<std::string>
        {
            if ( id == station_id )
            {
                return station_token;
            }

            return std::nullopt;
        };
        connections.answer = []( const std::string& id, const std::string& message ) -> std::optional<std::string>
        {
            return id + ": " + message;
        };

        return connections;
    }

    // The id is the one segment between /stations/ and /connection.
    //
    TEST( StationConnection, ReadsTheIdOfThePath )
    {
        EXPECT_EQ( station_id_of_connection_path( "/stations/st-7f3a/connection" ), "st-7f3a" );
        EXPECT_FALSE( station_id_of_connection_path( "/stations//connection" ) );
        EXPECT_FALSE( station_id_of_connection_path( "/stations/st-7f3a/x/connection" ) );
        EXPECT_FALSE( station_id_of_connection_path( "/stations/st-7f3a" ) );
        EXPECT_FALSE( station_id_of_connection_path( "/v1/stations/st-7f3a/connection" ) );
    }

    // An id of up to 32 characters of a-z, 0-9 and "-" is read; any other
    // id, too long, in capitals, with a control character, a space,
    // invalid UTF-8 or a letter outside a-z, makes no station connection.
    //
    TEST( StationConnection, ReadsOnlyAnIdOfSmallLettersDigitsAndDashes )
    {
        const std::string longest( 32, 'a' );
        EXPECT_EQ( station_id_of_connection_path( "/stations/" + longest + "/connection" ), longest );
        EXPECT_EQ( station_id_of_connection_path( "/stations/0-9-z/connection" ), "0-9-z" );

        const std::vector<std::string> refused = {
            std::string( 33, 'a' ),
            "ST-7F3A",
            "st_7f3a",
            "st.7f3a",
            "st 7f3a",
            "st-7f3a\r\nfake line",
            "st-\x1b[31m",
            "st-\xff",
            "st-Київ",
        };
        for ( const std::string& id : refused )
        {
            EXPECT_FALSE( station_id_of_connection_path( "/stations/" + id + "/connection" ) ) << id;
        }
    }

    // Basic credentials are read in any case of the scheme; the password
    // may hold a colon and any UTF-8 text; broken ones give nothing.
    //
    TEST( StationConnection, ReadsBasicCredentials )
    {
        const auto credentials = read_basic_credentials( station_basic );
        ASSERT_TRUE( credentials );
        EXPECT_EQ( credentials->user, station_id );
        EXPECT_EQ( credentials->password, station_token );

        const auto with_colon = read_basic_credentials( "basic  c3QtN2YzYTphOmI=" );
        ASSERT_TRUE( with_colon );
        EXPECT_EQ( with_colon->password, "a:b" );

        const auto in_utf8 = read_basic_credentials( "Basic c3QtN2YzYTrQv9Cw0YDQvtC70Yzwn5SM" );
        ASSERT_TRUE( in_utf8 );
        EXPECT_EQ( in_utf8->password, "пароль\U0001F50C" );

        const auto empty_password = read_basic_credentials( "Basic c3QtN2YzYTo=" );
        ASSERT_TRUE( empty_password );
        EXPECT_EQ( empty_password->password, "" );

        EXPECT_FALSE( read_basic_credentials( "" ) );
        EXPECT_FALSE( read_basic_credentials( "Bearer c3QtN2YzYTo=" ) );
        EXPECT_FALSE( read_basic_credentials( "Basic c3QtN2YzYQ==" ) );  // No colon
        EXPECT_FALSE( read_basic_credentials( "Basic c3QtN2YzYTo" ) );   // Not a multiple of 4
        EXPECT_FALSE( read_basic_credentials( "Basic c3Qt=2YzYTo=" ) );  // "=" inside
        EXPECT_FALSE( read_basic_credentials( "Basic c3QtN2YzYTo*" ) );  // Not of the alphabet
    }

    // The subprotocol is found in a list with spaces around the names, and
    // only by its exact name.
    //
    TEST( StationConnection, FindsTheSubprotocolInTheList )
    {
        EXPECT_TRUE( offers_subprotocol( "ocpp1.6", "ocpp1.6" ) );
        EXPECT_TRUE( offers_subprotocol( "ocpp2.0.1, ocpp1.6", "ocpp1.6" ) );
        EXPECT_TRUE( offers_subprotocol( " ocpp1.6 ,ocpp2.0.1", "ocpp1.6" ) );
        EXPECT_FALSE( offers_subprotocol( "", "ocpp1.6" ) );
        EXPECT_FALSE( offers_subprotocol( "ocpp1.6x", "ocpp1.6" ) );
        EXPECT_FALSE( offers_subprotocol( "OCPP1.6", "ocpp1.6" ) );
        EXPECT_FALSE( offers_subprotocol( "ocpp2.0.1", "ocpp1.6" ) );
    }

    // The right id, token and subprotocol pass; a wrong user name, an
    // unknown station and a wrong token all get the same 401, and a
    // missing subprotocol 400.
    //
    TEST( StationConnection, RefusesWrongCredentialsAndAnotherSubprotocol )
    {
        const StationConnections connections = echo_connections();
        EXPECT_FALSE( refuse_station_connection( connections, station_id, station_basic, "ocpp1.6" ) );

        // "st-0000:test-station-token" and "st-7f3a:wrong".
        const std::string other_user = "Basic c3QtMDAwMDp0ZXN0LXN0YXRpb24tdG9rZW4=";
        const std::string wrong_token = "Basic c3QtN2YzYTp3cm9uZw==";
        for ( const auto& [id, authorization] :
              { std::pair{ station_id, other_user },
                std::pair{ std::string( "st-0000" ), other_user },
                std::pair{ station_id, wrong_token },
                std::pair{ station_id, std::string() } } )
        {
            const auto refusal = refuse_station_connection( connections, id, authorization, "ocpp1.6" );
            ASSERT_TRUE( refusal ) << id << " " << authorization;
            EXPECT_EQ( refusal->status, 401 );
            EXPECT_NE( refusal->body.find( "\"unauthorized\"" ), std::string::npos );
            EXPECT_EQ( refusal->body.find( station_token ), std::string::npos );
        }

        const auto other_protocol = refuse_station_connection( connections, station_id, station_basic, "ocpp2.0.1" );
        ASSERT_TRUE( other_protocol );
        EXPECT_EQ( other_protocol->status, 400 );
        EXPECT_NE( other_protocol->body.find( "\"invalid_request\"" ), std::string::npos );
    }

    // A client of the HTTP library for the connection of a station, with
    // the subprotocol and the credentials given and a short read timeout.
    //
    class StationClient
    {
    public:
        StationClient(
            const RunningServer& server,
            const std::string& id,
            const std::string& token,
            const std::string& subprotocol = "ocpp1.6" )
            : client_( server.station_url( id ), httplib::Headers{ { "Sec-WebSocket-Protocol", subprotocol } } )
        {
            client_.set_basic_auth( id, token );
            client_.set_read_timeout( std::chrono::seconds{ 5 } );
        }

        httplib::ws::WebSocketClient& operator*()
        {
            return client_;
        }

        httplib::ws::WebSocketClient* operator->()
        {
            return &client_;
        }

    private:
        httplib::ws::WebSocketClient client_;
    };

    // The station with its token and the subprotocol connects, gets the
    // subprotocol back in the answer 101, and its messages are answered.
    //
    TEST( StationConnection, OpensWithTheRightTokenAndRepeatsTheSubprotocol )
    {
        const RunningServer server( ev_charging::http::Router{}, echo_connections() );
        ASSERT_TRUE( server.bound() );

        StationClient station( server, station_id, station_token );
        const httplib::ws::Result opened = station->connect();
        ASSERT_TRUE( opened ) << opened.status();
        EXPECT_EQ( opened.status(), 101 );
        EXPECT_EQ( station->subprotocol(), "ocpp1.6" );

        ASSERT_TRUE( station->send( "[2,\"1\",\"Heartbeat\",{}]" ) );
        std::string answer;
        ASSERT_EQ( station->read( answer ), httplib::ws::Text );
        EXPECT_EQ( answer, "st-7f3a: [2,\"1\",\"Heartbeat\",{}]" );
    }

    // A wrong token, an unknown station and another subprotocol do not
    // open the connection; the server answers 401 or 400 instead of 101.
    //
    TEST( StationConnection, DoesNotOpenWithAWrongTokenOrAnotherSubprotocol )
    {
        const RunningServer server( ev_charging::http::Router{}, echo_connections() );
        ASSERT_TRUE( server.bound() );

        StationClient wrong_token( server, station_id, "wrong" );
        const httplib::ws::Result refused = wrong_token->connect();
        EXPECT_FALSE( refused );
        EXPECT_EQ( refused.status(), 401 );
        EXPECT_FALSE( wrong_token->is_open() );

        StationClient unknown( server, "st-0000", station_token );
        const httplib::ws::Result unknown_refused = unknown->connect();
        EXPECT_FALSE( unknown_refused );
        EXPECT_EQ( unknown_refused.status(), 401 );

        StationClient other_protocol( server, station_id, station_token, "ocpp2.0.1" );
        const httplib::ws::Result protocol_refused = other_protocol->connect();
        EXPECT_FALSE( protocol_refused );
        EXPECT_EQ( protocol_refused.status(), 400 );
        EXPECT_FALSE( other_protocol->is_open() );
    }

    // The path is no route for a plain request: it answers 404.
    //
    TEST( StationConnection, AnswersAPlainRequestToThePathWith404 )
    {
        const RunningServer server( ev_charging::http::Router{}, echo_connections() );
        ASSERT_TRUE( server.bound() );

        const httplib::Result reply = server.send( "GET", "/stations/st-7f3a/connection", station_basic );
        ASSERT_TRUE( reply );
        EXPECT_EQ( reply->status, 404 );
    }

    // A second connection of the station replaces the first: the server
    // closes the first one, and the second one is answered.
    //
    TEST( StationConnection, ASecondConnectionReplacesTheFirst )
    {
        const RunningServer server( ev_charging::http::Router{}, echo_connections() );
        ASSERT_TRUE( server.bound() );

        StationClient first( server, station_id, station_token );
        ASSERT_TRUE( first->connect() );
        StationClient second( server, station_id, station_token );
        ASSERT_TRUE( second->connect() );

        // The answer on the second connection shows that the server serves
        // it, and so has replaced the first one.
        std::string message;
        ASSERT_TRUE( second->send( "[2,\"2\",\"Heartbeat\",{}]" ) );
        ASSERT_EQ( second->read( message ), httplib::ws::Text );
        EXPECT_EQ( message, "st-7f3a: [2,\"2\",\"Heartbeat\",{}]" );

        // The first connection gets the Close of the server and no answer.
        first->send( "[2,\"1\",\"Heartbeat\",{}]" );
        EXPECT_EQ( first->read( message ), httplib::ws::Fail );
        EXPECT_EQ( first->close_status(), httplib::ws::CloseStatus::GoingAway );
    }

    // More stations stay connected than the worker threads the HTTP library
    // has by default, and a request still gets its answer: the server has
    // a thread for each station on top of those for the other requests.
    // Without them the station past the threads of the library would not
    // open, and the request would wait for ever.
    //
    TEST( StationConnection, KeepsAThreadForEachStationAndForOtherRequests )
    {
        const std::size_t most_stations = CPPHTTPLIB_THREAD_POOL_MAX_COUNT + 4;
        StationConnections connections = echo_connections();
        connections.station_token = []( const std::string& ) -> std::optional<std::string>
        {
            return station_token;
        };
        connections.most_stations = most_stations;
        const RunningServer server( ev_charging::http::Router{}, connections );
        ASSERT_TRUE( server.bound() );

        std::vector<std::unique_ptr<StationClient>> stations;
        for ( std::size_t number = 0; number < most_stations; ++number )
        {
            const std::string id = "st-" + std::to_string( number );
            stations.push_back( std::make_unique<StationClient>( server, id, station_token ) );
            ASSERT_TRUE( ( *stations.back() )->connect() ) << "station " << id << " did not connect";
        }

        // The last station is served, and so is a plain request.
        std::string answer;
        ASSERT_TRUE( ( *stations.back() )->send( "[2,\"1\",\"Heartbeat\",{}]" ) );
        ASSERT_EQ( ( *stations.back() )->read( answer ), httplib::ws::Text );
        EXPECT_EQ( answer, "st-" + std::to_string( most_stations - 1 ) + ": [2,\"1\",\"Heartbeat\",{}]" );

        httplib::Client client( std::string( ev_charging::http::local_address ), server.port() );
        client.set_read_timeout( std::chrono::seconds{ 10 } );
        const httplib::Result reply = client.Get( "/health" );
        ASSERT_TRUE( reply );
        EXPECT_EQ( reply->status, 404 );
    }
}  // namespace
