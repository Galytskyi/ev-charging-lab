// Tests the check of the administrator token in the header Authorization:
// only the scheme Bearer with exactly the expected token passes, and the
// reply to every other request is 401 with the error body and the scheme
// to use.
//

#include "http/admin_token.h"

#include <gtest/gtest.h>
#include <optional>
#include <string>

namespace
{
    using ev_charging::http::bearer_token_matches;

    // The token the tests expect.
    //
    const std::string token = "dev-token.A1_~+/=";  // evc: not a secret

    // The scheme and the exact token pass; the scheme in another case and
    // more spaces before the token pass too.
    //
    TEST( AdminToken, TakesTheBearerSchemeWithTheExactToken )
    {
        EXPECT_TRUE( bearer_token_matches( "Bearer " + token, token ) );
        EXPECT_TRUE( bearer_token_matches( "bearer " + token, token ) );
        EXPECT_TRUE( bearer_token_matches( "BEARER   " + token, token ) );
    }

    // No header, another scheme, no space after the scheme and no token
    // are refused.
    //
    TEST( AdminToken, RefusesAnotherSchemeOrNoToken )
    {
        EXPECT_FALSE( bearer_token_matches( "", token ) );
        EXPECT_FALSE( bearer_token_matches( token, token ) );
        EXPECT_FALSE( bearer_token_matches( "Basic " + token, token ) );
        EXPECT_FALSE( bearer_token_matches( "Bearer" + token, token ) );
        EXPECT_FALSE( bearer_token_matches( "Bearer", token ) );
        EXPECT_FALSE( bearer_token_matches( "Bearer ", token ) );
        EXPECT_FALSE( bearer_token_matches( "Bearer  ", token ) );
    }

    // A token that differs anywhere, in its first, last or any other
    // character, in its case, or that is shorter or longer, is refused.
    //
    TEST( AdminToken, RefusesATokenThatDiffersAnywhere )
    {
        for ( std::size_t place = 0; place < token.size(); ++place )
        {
            std::string other = token;
            other[place] = other[place] == 'x' ? 'y' : 'x';
            EXPECT_FALSE( bearer_token_matches( "Bearer " + other, token ) ) << other;
        }

        EXPECT_FALSE( bearer_token_matches( "Bearer DEV-TOKEN.A1_~+/=", token ) );
        EXPECT_FALSE( bearer_token_matches( "Bearer " + token.substr( 0, token.size() - 1 ), token ) );
        EXPECT_FALSE( bearer_token_matches( "Bearer " + token + "x", token ) );
        EXPECT_FALSE( bearer_token_matches( "Bearer " + token + " ", token ) );
        EXPECT_FALSE( bearer_token_matches( "Bearer Київ", token ) );
    }

    // An empty expected token matches nothing, an empty given token neither.
    //
    TEST( AdminToken, AnEmptyExpectedTokenMatchesNothing )
    {
        EXPECT_FALSE( bearer_token_matches( "Bearer ", "" ) );
        EXPECT_FALSE( bearer_token_matches( "", "" ) );
    }

    // The credentials after a scheme are read for any scheme, in any
    // case, after one or more spaces; another scheme or no credentials
    // give nothing.
    //
    TEST( AdminToken, ReadsTheCredentialsAfterTheScheme )
    {
        using ev_charging::http::credentials_of_scheme;
        EXPECT_EQ( credentials_of_scheme( "Basic c3Q6dA==", "Basic" ), "c3Q6dA==" );
        EXPECT_EQ( credentials_of_scheme( "basic   c3Q6dA==", "Basic" ), "c3Q6dA==" );
        EXPECT_FALSE( credentials_of_scheme( "Bearer c3Q6dA==", "Basic" ) );
        EXPECT_FALSE( credentials_of_scheme( "Basicc3Q6dA==", "Basic" ) );
        EXPECT_FALSE( credentials_of_scheme( "Basic ", "Basic" ) );
    }

    // The comparison in constant time tells equal texts from texts that
    // differ in a character or in the length.
    //
    TEST( AdminToken, ComparesTextsInConstantTime )
    {
        using ev_charging::http::same_in_constant_time;
        EXPECT_TRUE( same_in_constant_time( "пароль", "пароль" ) );
        EXPECT_TRUE( same_in_constant_time( "", "" ) );
        EXPECT_FALSE( same_in_constant_time( "парол", "пароль" ) );
        EXPECT_FALSE( same_in_constant_time( "пароль1", "пароль" ) );
        EXPECT_FALSE( same_in_constant_time( "Пароль", "пароль" ) );
    }

    // The reply is 401 unauthorized with the error body and the header
    // WWW-Authenticate: Bearer.
    //
    TEST( AdminToken, RefusesWith401AndTheSchemeToUse )
    {
        const ev_charging::http::Reply reply = ev_charging::http::unauthorized_reply();

        EXPECT_EQ( reply.status, 401 );
        EXPECT_EQ( reply.content_type, "application/json; charset=utf-8" );
        EXPECT_EQ(
            reply.body,
            R"({"error":{"code":"unauthorized","message":"The request needs the administrator token in the header Authorization: Bearer <token>."}})" );
        ASSERT_EQ( reply.headers.size(), 1U );
        EXPECT_EQ( reply.headers[0].first, "WWW-Authenticate" );
        EXPECT_EQ( reply.headers[0].second, "Bearer" );
    }

    // The guard lets a request with the token go on and refuses the
    // others with the 401 reply.
    //
    TEST( AdminToken, GuardLetsOnlyTheTokenGoOn )
    {
        const ev_charging::http::Guard guard = ev_charging::http::admin_token_guard( token );

        EXPECT_FALSE( guard( ev_charging::http::Request{ "GET", "/v1/x", "Bearer " + token } ).has_value() );

        const std::optional<ev_charging::http::Reply> refused =
            guard( ev_charging::http::Request{ "GET", "/v1/x", "Bearer other" } );
        ASSERT_TRUE( refused.has_value() );
        EXPECT_EQ( refused->status, 401 );
    }
}  // namespace
