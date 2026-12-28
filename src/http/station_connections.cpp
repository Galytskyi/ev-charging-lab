#include "http/station_connections.h"

#include "http/admin_token.h"

#include <cstddef>
#include <cstdint>

namespace ev_charging::http
{
    namespace
    {
        // The scheme of the header Authorization that a station signs in
        // with.
        //
        constexpr std::string_view basic_scheme = "Basic";

        // The 64 characters of the standard alphabet of Base64, in the order
        // of their values 0 to 63.
        //
        constexpr std::string_view base64_alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

        // Base64 writes 3 bytes as 4 characters of 6 bits each.
        //
        constexpr std::size_t base64_group = 4;
        constexpr int bits_per_character = 6;
        constexpr int bits_per_byte = 8;
        constexpr std::uint32_t byte_mask = 0xFF;

        // Decodes Base64 of the standard alphabet with its padding "=", as
        // HTTP Basic writes it. Gives nothing for text whose length is not
        // a multiple of 4, a character outside the alphabet, or a "=" that
        // is not at the end.
        //
        std::optional<std::string> decode_base64( std::string_view text )
        {
            if ( text.size() % base64_group != 0 )
            {
                return std::nullopt;
            }

            // At most two characters of padding end the text.
            std::size_t padding = 0;
            while ( padding < 2 && !text.empty() && text.back() == '=' )
            {
                text.remove_suffix( 1 );
                ++padding;
            }

            std::string bytes;
            std::uint32_t bits = 0;
            int bit_count = 0;
            for ( const char character : text )
            {
                const std::size_t value = base64_alphabet.find( character );
                if ( value == std::string_view::npos )
                {
                    return std::nullopt;
                }

                bits = ( bits << bits_per_character ) | static_cast<std::uint32_t>( value );
                bit_count += bits_per_character;
                if ( bit_count >= bits_per_byte )
                {
                    bit_count -= bits_per_byte;
                    bytes.push_back( static_cast<char>( ( bits >> bit_count ) & byte_mask ) );
                }
            }

            return bytes;
        }

        // The reply that refuses a station without the right credentials.
        //
        Reply unauthorized_station_reply()
        {
            Reply reply = error_reply(
                status_unauthorized,
                "unauthorized",
                "The station connection needs the id of the station and its token in the header Authorization: "
                "Basic." );
            reply.headers.emplace_back( "WWW-Authenticate", "Basic realm=\"stations\"" );

            return reply;
        }
    }  // namespace

    std::optional<std::string> station_id_of_connection_path( std::string_view path )
    {
        if ( path.size() <= station_connection_prefix.size() + station_connection_suffix.size() ||
             path.substr( 0, station_connection_prefix.size() ) != station_connection_prefix ||
             path.substr( path.size() - station_connection_suffix.size() ) != station_connection_suffix )
        {
            return std::nullopt;
        }

        path.remove_prefix( station_connection_prefix.size() );
        path.remove_suffix( station_connection_suffix.size() );
        if ( path.size() > station_id_max_length )
        {
            return std::nullopt;
        }
        for ( const char character : path )
        {
            const bool allowed = ( character >= 'a' && character <= 'z' ) || ( character >= '0' && character <= '9' ) ||
                                 character == '-';
            if ( !allowed )
            {
                return std::nullopt;
            }
        }

        return std::string( path );
    }

    std::optional<BasicCredentials> read_basic_credentials( const std::string_view authorization )
    {
        const std::optional<std::string_view> encoded = credentials_of_scheme( authorization, basic_scheme );
        if ( !encoded )
        {
            return std::nullopt;
        }

        const std::optional<std::string> decoded = decode_base64( *encoded );
        if ( !decoded )
        {
            return std::nullopt;
        }

        const std::size_t colon = decoded->find( ':' );
        if ( colon == std::string::npos )
        {
            return std::nullopt;
        }

        return BasicCredentials{ decoded->substr( 0, colon ), decoded->substr( colon + 1 ) };
    }

    bool offers_subprotocol( const std::string_view protocols, const std::string_view subprotocol )
    {
        std::size_t start = 0;
        while ( start <= protocols.size() )
        {
            const std::size_t comma = protocols.find( ',', start );
            const std::size_t end = comma == std::string_view::npos ? protocols.size() : comma;
            std::string_view offered = protocols.substr( start, end - start );

            // The spaces around a name are not part of it.
            const std::size_t first = offered.find_first_not_of( " \t" );
            offered = first == std::string_view::npos ? std::string_view{} : offered.substr( first );
            const std::size_t last = offered.find_last_not_of( " \t" );
            offered = last == std::string_view::npos ? std::string_view{} : offered.substr( 0, last + 1 );

            if ( !subprotocol.empty() && offered == subprotocol )
            {
                return true;
            }
            start = end + 1;
        }

        return false;
    }

    std::optional<Reply> refuse_station_connection(
        const StationConnections& connections,
        const std::string& station_id,
        const std::string_view authorization,
        const std::string_view protocols )
    {
        const std::optional<BasicCredentials> credentials = read_basic_credentials( authorization );
        const std::optional<std::string> token =
            connections.station_token ? connections.station_token( station_id ) : std::nullopt;
        if ( !credentials || credentials->user != station_id || !token || token->empty() ||
             !same_in_constant_time( credentials->password, *token ) )
        {
            return unauthorized_station_reply();
        }

        if ( !offers_subprotocol( protocols, connections.subprotocol ) )
        {
            return error_reply(
                status_bad_request,
                "invalid_request",
                "The station connection needs the subprotocol " + connections.subprotocol +
                    " in the header Sec-WebSocket-Protocol." );
        }

        return std::nullopt;
    }
}  // namespace ev_charging::http
