// Tests GET and PUT /v1/languages against a real server of the service,
// with the languages en, uk and de available:
//
//   GET                                    --> 200 en and uk allowed, en default
//   PUT {"allowed":["uk","de"],"default":"uk"} --> 200, and GET gives it
//   PUT a body that breaks a rule          --> 400 invalid_request, nothing changes
//   either without the administrator token --> 401 unauthorized
//

#include "application/language_settings.h"
#include "application/station_list.h"
#include "composition/service.h"
#include "infrastructure/system_clock.h"
#include "running_server.h"

#include <filesystem>
#include <gtest/gtest.h>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace
{
    using ev_charging::test_support::RunningServer;
    using nlohmann::json;

    // The administrator token of the tests.
    //
    const std::string admin_token = "test-admin-token";  // evc: not a secret

    // The body of the reply of GET after a start with en, uk and de.
    //
    const json initial_languages =
        json::parse( R"({"available":["de","en","uk"],"allowed":["en","uk"],"default":"en"})" );

    // The service with the languages of the tests, on a free port.
    //
    class LanguagesRouteTest : public testing::Test
    {
    protected:
        // Sends the request with the administrator token and gives the
        // body as JSON; the status must be the one expected.
        //
        json send( const std::string& method, const std::string& body, const int expected_status ) const
        {
            const httplib::Result reply = server.send( method, "/v1/languages", "Bearer " + admin_token, body );
            EXPECT_TRUE( reply ) << method << " " << body;
            if ( !reply )
            {
                return json();
            }
            EXPECT_EQ( reply->status, expected_status ) << method << " " << body << ": " << reply->body;
            EXPECT_EQ( reply->get_header_value( "Content-Type" ), "application/json; charset=utf-8" );

            return json::parse( reply->body );
        }

        // The message of the 400 reply to the body of PUT; the setting
        // must stay as it was.
        //
        std::string refusal_of( const std::string& body ) const
        {
            const json reply = send( "PUT", body, 400 );
            EXPECT_EQ( reply["error"]["code"], "invalid_request" ) << body;
            EXPECT_EQ( send( "GET", "", 200 ), initial_languages ) << body;

            return reply["error"]["message"].get<std::string>();
        }

        ev_charging::infrastructure::SystemClock clock;
        ev_charging::application::StationList stations{ clock };
        ev_charging::test_support::NoStationStarter no_starter{ stations };
        ev_charging::application::LanguageSettings languages{ std::vector<std::string>{ "de", "en", "uk" } };
        RunningServer server{ ev_charging::composition::build_router(
            std::filesystem::path(),
            admin_token,
            {},
            stations,
            no_starter.starter,
            no_starter.stopper,
            languages ) };
    };

    // After a start, en and uk are allowed and en is the default.
    //
    TEST_F( LanguagesRouteTest, AnswersTheLanguagesOfAStart )
    {
        ASSERT_TRUE( server.bound() );

        EXPECT_EQ( send( "GET", "", 200 ), initial_languages );
    }

    // A setting that keeps the rules is answered with the new languages,
    // and GET gives it from then on.
    //
    TEST_F( LanguagesRouteTest, TakesANewSetting )
    {
        ASSERT_TRUE( server.bound() );
        const json changed = json::parse( R"({"available":["de","en","uk"],"allowed":["uk","de"],"default":"uk"})" );

        EXPECT_EQ( send( "PUT", R"({"allowed":["uk","de"],"default":"uk","later_field":1})", 200 ), changed );
        EXPECT_EQ( send( "GET", "", 200 ), changed );
    }

    // A setting that breaks a rule of allowed or default is 400, with the
    // field and the code in the message, and nothing changes.
    //
    TEST_F( LanguagesRouteTest, RefusesASettingThatBreaksARule )
    {
        ASSERT_TRUE( server.bound() );

        EXPECT_EQ(
            refusal_of( R"({"allowed":["en"],"default":"uk"})" ),
            "The field default must be one of the languages of allowed: en." );
        EXPECT_EQ(
            refusal_of( R"({"allowed":[],"default":"en"})" ), "The field allowed must hold at least one language." );
        EXPECT_EQ(
            refusal_of( R"({"allowed":["en","fr"],"default":"en"})" ),
            "The field allowed holds fr, which has no translation file; the available languages are de, en, uk." );
        EXPECT_EQ(
            refusal_of( R"({"allowed":["uk","uk"],"default":"uk"})" ), "The field allowed holds uk more than once." );
    }

    // The codes of allowed are checked one by one, so the first wrong code
    // is named: the second uk comes before fr, which has no file.
    //
    TEST_F( LanguagesRouteTest, NamesTheFirstWrongCodeOfAllowed )
    {
        ASSERT_TRUE( server.bound() );

        EXPECT_EQ(
            refusal_of( R"({"allowed":["uk","uk","fr"],"default":"uk"})" ),
            "The field allowed holds uk more than once." );
        EXPECT_EQ(
            refusal_of( R"({"allowed":["fr","uk","uk"],"default":"uk"})" ),
            "The field allowed holds fr, which has no translation file; the available languages are de, en, uk." );
    }

    // A body that cannot be read is 400 with what is wrong in it, and
    // nothing changes.
    //
    TEST_F( LanguagesRouteTest, RefusesABodyThatCannotBeRead )
    {
        ASSERT_TRUE( server.bound() );

        EXPECT_EQ( refusal_of( "{\"allowed\":[\"en\"],\"default\":\"\xFF\"}" ), "The body is not valid UTF-8." );
        EXPECT_EQ( refusal_of( R"({"allowed":["en"],)" ), "The body is not valid JSON in UTF-8." );
        EXPECT_EQ( refusal_of( R"(["en"])" ), "The body must be a JSON object." );
        EXPECT_EQ( refusal_of( R"({"default":"en"})" ), "The field allowed is required." );
        EXPECT_EQ(
            refusal_of( R"({"allowed":"en","default":"en"})" ),
            "The field allowed must be a list of language codes in quotes." );
        EXPECT_EQ(
            refusal_of( R"({"allowed":["en",1],"default":"en"})" ),
            "The field allowed must be a list of language codes in quotes." );
        EXPECT_EQ( refusal_of( R"({"allowed":["en"]})" ), "The field default is required." );
        EXPECT_EQ(
            refusal_of( R"({"allowed":["en"],"default":["en"]})" ),
            "The field default must be a language code in quotes." );
    }

    // Without the administrator token both methods answer 401, and PUT
    // changes nothing; another method answers 405.
    //
    TEST_F( LanguagesRouteTest, NeedsTheAdministratorToken )
    {
        ASSERT_TRUE( server.bound() );

        for ( const char* method : { "GET", "PUT" } )
        {
            const httplib::Result reply =
                server.send( method, "/v1/languages", "", R"({"allowed":["uk"],"default":"uk"})" );
            ASSERT_TRUE( reply ) << method;
            EXPECT_EQ( reply->status, 401 ) << method;
            EXPECT_EQ( reply->get_header_value( "WWW-Authenticate" ), "Bearer" ) << method;
        }
        EXPECT_EQ( send( "GET", "", 200 ), initial_languages );

        const httplib::Result post = server.send( "POST", "/v1/languages", "Bearer " + admin_token, "{}" );
        ASSERT_TRUE( post );
        EXPECT_EQ( post->status, 405 );
    }
}  // namespace
