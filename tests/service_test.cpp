// Tests the HTTP server of the service through real connections: a server
// with the routes of the service listens on a free port of this computer,
// and a client of the HTTP library sends requests to it, because what a
// client receives depends on the library as much as on the routes.
//

#include "composition/command_line.h"
#include "composition/service.h"
#include "composition/settings.h"
#include "http/server.h"
#include "infrastructure/paths.h"
#include "infrastructure/station_profiles.h"
#include "infrastructure/system_clock.h"
#include "running_server.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace
{
    using ev_charging::http::local_address;
    using ev_charging::http::Router;
    using ev_charging::http::Server;
    using ev_charging::test_support::RunningServer;

    // A page folder that does not exist, for the tests that do not ask for
    // page files.
    //
    const std::filesystem::path no_page_folder;

    // The administrator token of the server of the tests.
    //
    const std::string admin_token = "test-admin-token";  // evc: not a secret

    // The list of stations of the tests that need no station: it stays
    // empty.
    //
    const ev_charging::infrastructure::SystemClock system_clock;
    ev_charging::application::StationList no_stations( system_clock );
    ev_charging::test_support::NoStationStarter no_starter( no_stations );

    // The languages of the tests that do not ask for them: none is
    // available.
    //
    ev_charging::application::LanguageSettings no_languages{ std::vector<std::string>() };

    // The router of the service with the page folder, the test token and
    // the profiles given, and no station.
    //
    Router service_router(
        const std::filesystem::path& page_folder,
        std::vector<ev_charging::domain::StationProfile> profiles = {} )
    {
        return ev_charging::composition::build_router(
            page_folder,
            admin_token,
            std::move( profiles ),
            no_stations,
            no_starter.starter,
            no_starter.stopper,
            no_languages );
    }

    // The value of the header Server the replies must carry.
    //
    const std::string expected_server_name = std::string( "EVChargingLab/" ) + EVC_EXPECTED_VERSION;

    // GET /health answers 200 with the status and the version in a JSON
    // body of UTF-8 text.
    //
    TEST( Service, AnswersHealthWithTheStatusAndTheVersion )
    {
        const RunningServer server( service_router( no_page_folder ) );
        ASSERT_TRUE( server.bound() );

        const httplib::Result reply = server.send( "GET", "/health" );
        ASSERT_TRUE( reply );
        EXPECT_EQ( reply->status, 200 );
        EXPECT_EQ( reply->get_header_value( "Content-Type" ), "application/json; charset=utf-8" );
        EXPECT_EQ( reply->body, std::string( "{\"status\":\"ok\",\"version\":\"" ) + EVC_EXPECTED_VERSION + "\"}" );
    }

    // Every reply names the service and its version in the header Server,
    // the replies the router makes by itself too.
    //
    TEST( Service, NamesItselfInTheServerHeaderOfEveryReply )
    {
        EXPECT_EQ( ev_charging::composition::server_name(), expected_server_name );

        const RunningServer server( service_router( no_page_folder ) );
        ASSERT_TRUE( server.bound() );

        const httplib::Result health = server.send( "GET", "/health" );
        ASSERT_TRUE( health );
        EXPECT_EQ( health->get_header_value( "Server" ), expected_server_name );

        const httplib::Result unknown = server.send( "GET", "/nope" );
        ASSERT_TRUE( unknown );
        EXPECT_EQ( unknown->status, 404 );
        EXPECT_EQ( unknown->get_header_value( "Server" ), expected_server_name );
    }

    // An unknown path answers 404 with the error body, in JSON. The client
    // sends the letters of the path percent-encoded, as browsers and curl
    // do; the message quotes them decoded.
    //
    TEST( Service, AnswersAnUnknownPathWithTheErrorBody )
    {
        const RunningServer server( service_router( no_page_folder ) );
        ASSERT_TRUE( server.bound() );

        const httplib::Result reply = server.send( "GET", "/%D0%9A%D0%B8%D1%97%D0%B2" );
        ASSERT_TRUE( reply );
        EXPECT_EQ( reply->status, 404 );
        EXPECT_EQ( reply->get_header_value( "Content-Type" ), "application/json; charset=utf-8" );
        EXPECT_EQ( reply->body, R"({"error":{"code":"route_not_found","message":"No route for the path /Київ."}})" );
    }

    // HEAD /health answers like GET, with the headers and no body.
    //
    TEST( Service, AnswersHeadOfHealthWithoutABody )
    {
        const RunningServer server( service_router( no_page_folder ) );
        ASSERT_TRUE( server.bound() );

        const httplib::Result reply = server.send( "HEAD", "/health" );
        ASSERT_TRUE( reply );
        EXPECT_EQ( reply->status, 200 );
        EXPECT_EQ( reply->get_header_value( "Server" ), expected_server_name );
        EXPECT_TRUE( reply->body.empty() );
    }

    // A request under /v1/ without the administrator token, or with
    // another one or another scheme, is refused with 401, the error body
    // and the scheme to use, also on a path no route has. With the token
    // it goes on to the router, which answers 404 for that path.
    //
    TEST( Service, RefusesAV1RequestWithoutTheAdministratorToken )
    {
        const RunningServer server( service_router( no_page_folder ) );
        ASSERT_TRUE( server.bound() );

        const std::vector<std::string> refused_authorizations = {
            "", "Bearer wrong-token", "Bearer " + admin_token + "x", "Basic " + admin_token, admin_token };
        for ( const std::string& authorization : refused_authorizations )
        {
            const httplib::Result reply = server.send( "GET", "/v1/nope", authorization );
            ASSERT_TRUE( reply ) << authorization;
            EXPECT_EQ( reply->status, 401 ) << authorization;
            EXPECT_EQ( reply->get_header_value( "WWW-Authenticate" ), "Bearer" );
            EXPECT_EQ( reply->get_header_value( "Content-Type" ), "application/json; charset=utf-8" );
            EXPECT_EQ(
                reply->body,
                R"({"error":{"code":"unauthorized","message":"The request needs the administrator token in the header Authorization: Bearer <token>."}})" );
            EXPECT_EQ( reply->body.find( admin_token ), std::string::npos );
        }

        const httplib::Result with_token = server.send( "GET", "/v1/nope", "Bearer " + admin_token );
        ASSERT_TRUE( with_token );
        EXPECT_EQ( with_token->status, 404 );

        const httplib::Result other_case = server.send( "GET", "/v1/nope", "bearer " + admin_token );
        ASSERT_TRUE( other_case );
        EXPECT_EQ( other_case->status, 404 );
    }

    // A body of up to 64 KiB is read and goes to the router, which refuses
    // a request without the token; a longer body is not read, and the
    // request gets 413 with the error body before any token is checked or
    // route found, whatever its method and path.
    //
    TEST( Service, RefusesABodyLongerThan64KiB )
    {
        const RunningServer server( service_router( no_page_folder ) );
        ASSERT_TRUE( server.bound() );

        const std::size_t limit = 64 * 1024;
        const httplib::Result at_limit = server.send( "POST", "/v1/stations", "", std::string( limit, 'a' ) );
        ASSERT_TRUE( at_limit );
        EXPECT_EQ( at_limit->status, 401 );

        for ( const std::string& method : { "POST", "PUT", "PATCH", "DELETE" } )
        {
            for ( const std::string& path : { "/v1/stations", "/nope" } )
            {
                const httplib::Result reply = server.send( method, path, "", std::string( limit + 1, 'a' ) );
                ASSERT_TRUE( reply ) << method << " " << path;
                EXPECT_EQ( reply->status, 413 ) << method << " " << path;
                EXPECT_EQ( reply->get_header_value( "Content-Type" ), "application/json; charset=utf-8" );
                EXPECT_EQ(
                    reply->body,
                    R"({"error":{"code":"request_too_large","message":"The body of the request is longer than 64 KiB."}})" );
            }
        }
    }

    // GET /v1/station-profiles with the token lists the profiles in their
    // order, with every field, a Ukrainian title as UTF-8 text and a power
    // that is not whole as it is; whole powers have no fraction.
    //
    TEST( Service, ListsTheStationProfilesWithTheToken )
    {
        ev_charging::domain::StationProfile profile;
        profile.id = "ac-7-type2";
        profile.title = "Настінна станція, 7.4 кВт";
        profile.current = ev_charging::domain::Current::ac;
        profile.max_station_power_kw = 7.4;
        profile.protocol = ev_charging::domain::Protocol::ocpp_1_6;
        profile.connectors = { { 1, ev_charging::domain::ConnectorType::type2, 7.4 } };

        ev_charging::domain::StationProfile second = profile;
        second.id = "dc-150-ccs2";
        second.title = "DC";
        second.current = ev_charging::domain::Current::dc;
        second.max_station_power_kw = 150;
        second.protocol = ev_charging::domain::Protocol::ocpp_2_0_1;
        second.connectors = {
            { 1, ev_charging::domain::ConnectorType::ccs2, 150 },
            { 2, ev_charging::domain::ConnectorType::chademo, 50 } };

        const RunningServer server( service_router( no_page_folder, { profile, second } ) );
        ASSERT_TRUE( server.bound() );

        const httplib::Result reply = server.send( "GET", "/v1/station-profiles", "Bearer " + admin_token );
        ASSERT_TRUE( reply );
        EXPECT_EQ( reply->status, 200 );
        EXPECT_EQ( reply->get_header_value( "Content-Type" ), "application/json; charset=utf-8" );
        EXPECT_EQ(
            reply->body,
            R"({"profiles":[)"
            R"({"id":"ac-7-type2","title":"Настінна станція, 7.4 кВт","current":"ac","max_station_power_kw":7.4,)"
            R"("protocol":"ocpp1.6","connectors":[{"id":1,"type":"type2","max_power_kw":7.4}]},)"
            R"({"id":"dc-150-ccs2","title":"DC","current":"dc","max_station_power_kw":150,"protocol":"ocpp2.0.1",)"
            R"("connectors":[{"id":1,"type":"ccs2","max_power_kw":150},{"id":2,"type":"chademo","max_power_kw":50}]})"
            R"(]})" );
    }

    // The built-in profiles of the repository are all listed, and the
    // route without the token is 401.
    //
    TEST( Service, ListsTheBuiltInProfilesOnlyWithTheToken )
    {
        const RunningServer server( service_router(
            no_page_folder,
            ev_charging::infrastructure::read_station_profiles(
                ev_charging::infrastructure::path_from_utf8( EVC_BUILT_IN_PROFILES ) ) ) );
        ASSERT_TRUE( server.bound() );

        const httplib::Result reply = server.send( "GET", "/v1/station-profiles", "Bearer " + admin_token );
        ASSERT_TRUE( reply );
        ASSERT_EQ( reply->status, 200 );
        const nlohmann::json body = nlohmann::json::parse( reply->body );
        ASSERT_EQ( body.at( "profiles" ).size(), 5U );
        EXPECT_EQ( body["profiles"][0]["id"], "ac-7-type2" );
        EXPECT_EQ( body["profiles"][2]["id"], "dc-50-multi" );
        EXPECT_EQ( body["profiles"][2]["connectors"][2]["type"], "type2" );
        EXPECT_EQ( body["profiles"][4]["id"], "dc-350-hpc" );

        const httplib::Result without_token = server.send( "GET", "/v1/station-profiles" );
        ASSERT_TRUE( without_token );
        EXPECT_EQ( without_token->status, 401 );
        EXPECT_EQ( without_token->body.find( "profiles" ), std::string::npos );
    }

    // A port that a server holds cannot be taken by a second one.
    //
    TEST( Service, CannotTakeAPortThatIsHeld )
    {
        const RunningServer first( Router{} );
        ASSERT_TRUE( first.bound() );

        Server second( Router{}, expected_server_name );
        EXPECT_FALSE( second.bind( local_address, first.port() ) );
    }

    // The service exits with code 1 when its port is held by another
    // server.
    //
    TEST( Service, ExitsWithCodeOneWhenThePortIsHeld )
    {
        const RunningServer holder( Router{} );
        ASSERT_TRUE( holder.bound() );

        ev_charging::composition::Settings settings;
        settings.port = holder.port();
        settings.port_is_default = false;
        settings.admin_token = admin_token;

        EXPECT_EQ(
            ev_charging::composition::run_service( settings, {}, {} ), ev_charging::composition::exit_runtime_error );
    }

    // A stop that comes before listen is not lost: listen returns at once.
    //
    TEST( Service, ListenReturnsAtOnceAfterAnEarlyStop )
    {
        Server server( Router{}, expected_server_name );
        ASSERT_TRUE( server.bind( local_address, 0 ) );

        server.stop();
        EXPECT_TRUE( server.listen() );
    }

    // A page folder "Київ Подъезд Crème 🔌/ui" in the temporary folder of
    // the system with the files index.html and app.js, and the file
    // CMakeLists.txt next to ui, outside it, which no request may read. It
    // is removed when the object ends.
    //
    class PageFolder
    {
    public:
        PageFolder()
        {
            remove_all();
            std::filesystem::create_directories( folder() );
            write_file( folder() / "index.html", "<p>Київ</p>" );
            write_file( folder() / "app.js", "export {};" );
            write_file( folder().parent_path() / "CMakeLists.txt", outside_text );
        }

        ~PageFolder()
        {
            remove_all();
        }

        PageFolder( const PageFolder& ) = delete;
        PageFolder& operator=( const PageFolder& ) = delete;

        // The folder ui with the page files.
        //
        static std::filesystem::path folder()
        {
            return top() / ev_charging::infrastructure::path_from_utf8( "Київ Подъезд Crème 🔌" ) / "ui";
        }

        // The text of the file outside the folder.
        //
        static constexpr const char* outside_text = "outside the page folder";

    private:
        // The folder of this test in the temporary folder of the system.
        //
        static std::filesystem::path top()
        {
            return std::filesystem::temp_directory_path() / "evc-service-page-test";
        }

        static void write_file( const std::filesystem::path& path, const std::string& text )
        {
            std::ofstream stream( path, std::ios::binary );
            stream << text;
        }

        static void remove_all()
        {
            std::error_code error;
            std::filesystem::remove_all( top(), error );
        }
    };

    // GET /ui/ answers 200 with index.html of the page folder, as HTML in
    // UTF-8.
    //
    TEST( Service, AnswersThePageAtUi )
    {
        const PageFolder page;
        const RunningServer server( service_router( PageFolder::folder() ) );
        ASSERT_TRUE( server.bound() );

        const httplib::Result reply = server.send( "GET", "/ui/" );
        ASSERT_TRUE( reply );
        EXPECT_EQ( reply->status, 200 );
        EXPECT_EQ( reply->get_header_value( "Content-Type" ), "text/html; charset=utf-8" );
        EXPECT_EQ( reply->get_header_value( "X-Content-Type-Options" ), "nosniff" );
        EXPECT_EQ( reply->get_header_value( "Server" ), expected_server_name );
        EXPECT_EQ( reply->body, "<p>Київ</p>" );

        const httplib::Result script = server.send( "GET", "/ui/app.js" );
        ASSERT_TRUE( script );
        EXPECT_EQ( script->status, 200 );
        EXPECT_EQ( script->get_header_value( "Content-Type" ), "text/javascript; charset=utf-8" );
        EXPECT_EQ( script->body, "export {};" );
    }

    // GET /ui, without the slash, sends the browser to /ui/ with 301.
    //
    TEST( Service, RedirectsUiToThePathWithTheSlash )
    {
        const PageFolder page;
        const RunningServer server( service_router( PageFolder::folder() ) );
        ASSERT_TRUE( server.bound() );

        const httplib::Result reply = server.send( "GET", "/ui" );
        ASSERT_TRUE( reply );
        EXPECT_EQ( reply->status, 301 );
        EXPECT_EQ( reply->get_header_value( "Location" ), "/ui/" );
        EXPECT_TRUE( reply->body.empty() );
    }

    // A file the page folder does not have answers 404 file_not_found.
    //
    TEST( Service, AnswersAMissingPageFileWith404 )
    {
        const PageFolder page;
        const RunningServer server( service_router( PageFolder::folder() ) );
        ASSERT_TRUE( server.bound() );

        const httplib::Result reply = server.send( "GET", "/ui/missing.js" );
        ASSERT_TRUE( reply );
        EXPECT_EQ( reply->status, 404 );
        EXPECT_EQ( reply->get_header_value( "Content-Type" ), "application/json; charset=utf-8" );
        EXPECT_EQ( reply->body, R"({"error":{"code":"file_not_found","message":"The page has no file missing.js."}})" );
    }

    // Every way out of the page folder answers 404, plain or
    // percent-encoded, with "/" or "\", and the file next to the folder is
    // never sent.
    //
    TEST( Service, AnswersEveryWayOutOfThePageFolderWith404 )
    {
        const PageFolder page;
        const RunningServer server( service_router( PageFolder::folder() ) );
        ASSERT_TRUE( server.bound() );

        const std::vector<std::string> paths = {
            "/ui/../CMakeLists.txt",
            "/ui/%2e%2e/CMakeLists.txt",
            "/ui/%2E%2E/CMakeLists.txt",
            "/ui/..%2fCMakeLists.txt",
            "/ui/..%5cCMakeLists.txt",
            "/ui/%2e%2e%2fCMakeLists.txt",
            "/ui/./../CMakeLists.txt",
            "/ui//CMakeLists.txt",
            "/ui/%00/../CMakeLists.txt",
        };

        for ( const std::string& path : paths )
        {
            const httplib::Result reply = server.send( "GET", path );
            ASSERT_TRUE( reply ) << path;
            EXPECT_EQ( reply->status, 404 ) << path;
            EXPECT_EQ( reply->body.find( PageFolder::outside_text ), std::string::npos ) << path;
        }
    }
}  // namespace
