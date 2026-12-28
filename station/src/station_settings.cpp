// Reads and checks the settings of the station. Each variable has a
// function that turns its text into a value or refuses it with a message
// for a person; read_station_settings calls them one after another.
//

#include "station_settings.h"

#include "domain/utf8_text.h"
#include "profile_text.h"
#include "text/environment.h"

#include <httplib.h>
#include <stdexcept>

namespace ev_charging::station
{
    namespace
    {
        // The start of every address of the service. The connection is
        // plain WebSocket; an address with TLS comes later.
        //
        constexpr std::string_view websocket_scheme = "ws://";

        // Reads one variable through the reader. A variable that is not
        // set, is empty or is not valid text is refused; why tells what the
        // station needs it for.
        //
        std::string read_required(
            const VariableReader& read_variable,
            const std::string_view variable,
            const std::string_view why )
        {
            const std::string name( variable );
            std::optional<std::string> value;
            try
            {
                value = read_variable( variable );
            }
            catch ( const std::range_error& )
            {
                throw SettingsError( name + ": the value is not valid text" );
            }

            if ( !value )
            {
                throw SettingsError( name + " is not set; the station needs " + std::string( why ) );
            }
            if ( value->empty() )
            {
                throw SettingsError( name + ": the value is empty; the station needs " + std::string( why ) );
            }

            return *value;
        }

        // True for the characters of a station id: a-z, 0-9 and "-".
        //
        bool is_id_character( const char character )
        {
            return ( character >= 'a' && character <= 'z' ) || ( character >= '0' && character <= '9' ) ||
                   character == '-';
        }

        // The id the service gave the station: a-z, 0-9 and "-", 1 to 32
        // characters, so it fits the path of the connection and the user
        // name of HTTP Basic, which may not hold a colon.
        //
        std::string parse_station_id( std::string value )
        {
            bool valid = value.size() <= longest_station_id;
            for ( const char character : value )
            {
                valid = valid && is_id_character( character );
            }
            if ( !valid )
            {
                throw SettingsError(
                    std::string( station_id_variable ) + ": \"" + value +
                    "\" is not a station id (a-z, 0-9 and -, 1 to " + std::to_string( longest_station_id ) +
                    " characters)" );
            }

            return value;
        }

        // The address must be ws:// and one the WebSocket client can use:
        // a host, an optional port and a path.
        //
        std::string parse_service_url( std::string value )
        {
            bool valid = value.compare( 0, websocket_scheme.size(), websocket_scheme ) == 0;
            if ( valid )
            {
                try
                {
                    valid = httplib::ws::WebSocketClient( value ).is_valid();
                }
                catch ( const std::invalid_argument& )
                {
                    valid = false;
                }
            }
            if ( !valid )
            {
                throw SettingsError(
                    std::string( service_url_variable ) + ": \"" + value +
                    "\" is not a WebSocket address (ws://<host>:<port>/stations/<id>/connection)" );
            }

            return value;
        }

        // The profile: text of at most longest_profile_text characters,
        // read with the rules of a profile, of a protocol this station
        // speaks.
        //
        domain::StationProfile parse_profile( const std::string& value )
        {
            const std::string name( station_profile_variable );
            if ( !domain::is_valid_utf8( value ) )
            {
                throw SettingsError( name + ": the value is not valid UTF-8 text" );
            }
            if ( domain::count_characters( value ) > longest_profile_text )
            {
                throw SettingsError(
                    name + ": the profile is longer than " + std::to_string( longest_profile_text ) + " characters" );
            }

            domain::StationProfile profile;
            try
            {
                profile = read_profile_text( value );
            }
            catch ( const ProfileTextError& error )
            {
                throw SettingsError( name + ": " + error.what() );
            }

            // OCPP 2.0.1 is listed in the profiles but not spoken yet.
            if ( profile.protocol != domain::Protocol::ocpp_1_6 )
            {
                throw SettingsError(
                    name + ": protocol: " + std::string( domain::protocol_name( profile.protocol ) ) +
                    " is not spoken by this station yet; it speaks " +
                    std::string( domain::protocol_name( domain::Protocol::ocpp_1_6 ) ) );
            }

            return profile;
        }
    }  // namespace

    StationSettings read_station_settings( const VariableReader& read_variable )
    {
        StationSettings settings;
        settings.station_id =
            parse_station_id( read_required( read_variable, station_id_variable, "the id the service gave it" ) );
        settings.service_url = parse_service_url(
            read_required( read_variable, service_url_variable, "the address of the service to connect to" ) );
        settings.token = read_required( read_variable, station_token_variable, "its token to connect" );
        settings.profile =
            parse_profile( read_required( read_variable, station_profile_variable, "its profile as JSON" ) );

        return settings;
    }

    StationSettings read_station_settings_from_environment()
    {
        return read_station_settings(
            []( const std::string_view name )
            {
                return text::environment_variable( name );
            } );
    }
}  // namespace ev_charging::station
