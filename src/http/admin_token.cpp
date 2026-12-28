#include "http/admin_token.h"

#include <cstddef>
#include <optional>
#include <utility>

namespace ev_charging::http
{
    namespace
    {
        // The scheme of the header Authorization that carries a token.
        //
        constexpr std::string_view bearer_scheme = "Bearer";

        // The letter in lower case, for ASCII letters alone: the scheme is
        // an ASCII word, compared without regard to case.
        //
        char ascii_lower( const char character )
        {
            if ( character >= 'A' && character <= 'Z' )
            {
                return static_cast<char>( character - 'A' + 'a' );
            }

            return character;
        }

        // True when the text starts with the scheme in any case.
        //
        bool starts_with_scheme( const std::string_view text, const std::string_view scheme )
        {
            if ( text.size() < scheme.size() )
            {
                return false;
            }

            for ( std::size_t place = 0; place < scheme.size(); ++place )
            {
                if ( ascii_lower( text[place] ) != ascii_lower( scheme[place] ) )
                {
                    return false;
                }
            }

            return true;
        }
    }  // namespace

    std::optional<std::string_view>
    credentials_of_scheme( const std::string_view authorization, const std::string_view scheme )
    {
        if ( !starts_with_scheme( authorization, scheme ) )
        {
            return std::nullopt;
        }

        // At least one space between the scheme and the credentials.
        std::string_view credentials = authorization.substr( scheme.size() );
        const std::size_t credentials_start = credentials.find_first_not_of( ' ' );
        if ( credentials_start == 0 || credentials_start == std::string_view::npos )
        {
            return std::nullopt;
        }
        credentials.remove_prefix( credentials_start );

        return credentials;
    }

    bool same_in_constant_time( const std::string_view given, const std::string_view expected )
    {
        unsigned int difference = given.size() == expected.size() ? 0U : 1U;
        for ( std::size_t place = 0; place < expected.size(); ++place )
        {
            const char given_character = place < given.size() ? given[place] : '\0';
            difference |= static_cast<unsigned char>( given_character ^ expected[place] );
        }

        return difference == 0U;
    }

    bool bearer_token_matches( const std::string_view authorization, const std::string_view expected_token )
    {
        if ( expected_token.empty() )
        {
            return false;
        }

        const std::optional<std::string_view> token = credentials_of_scheme( authorization, bearer_scheme );

        return token && same_in_constant_time( *token, expected_token );
    }

    Reply unauthorized_reply()
    {
        Reply reply = error_reply(
            status_unauthorized,
            "unauthorized",
            "The request needs the administrator token in the header Authorization: Bearer <token>." );
        reply.headers.emplace_back( "WWW-Authenticate", std::string( bearer_scheme ) );

        return reply;
    }

    Guard admin_token_guard( std::string expected_token )
    {
        return [token = std::move( expected_token )]( const Request& request ) -> std::optional<Reply>
        {
            if ( bearer_token_matches( request.authorization, token ) )
            {
                return std::nullopt;
            }

            return unauthorized_reply();
        };
    }
}  // namespace ev_charging::http
