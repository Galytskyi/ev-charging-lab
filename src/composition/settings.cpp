// Reads and checks the settings of the service. Each setting has a function
// that turns the text of its variable into a value or refuses it with a
// message for a person; read_settings calls them one after another.
//

#include "composition/settings.h"

#include "infrastructure/paths.h"
#include "text/environment.h"

#include <algorithm>
#include <string>
#include <system_error>

namespace ev_charging::composition
{
    namespace
    {
        // The highest port number there is.
        //
        constexpr unsigned long highest_port = 65535;

        // The message for a value that breaks its rule, in the form
        //
        //   EVC_PORT: "80800" is not a port (1-65535)
        //
        // The value is quoted as it was given, so an empty value and spaces
        // are seen too; it may hold letters of any language.
        //
        std::string broken_rule_message(
            const std::string_view variable,
            const std::string_view value,
            const std::string_view rule )
        {
            std::string message( variable );
            message += ": \"";
            message += value;
            message += "\" ";
            message += rule;

            return message;
        }

        // True for the characters of a token in the header Authorization,
        // the token68 of the HTTP standard: A-Z, a-z, 0-9 and - . _ ~ + / =.
        //
        bool is_token_character( const char character )
        {
            const std::string_view others = "-._~+/=";

            return ( character >= 'A' && character <= 'Z' ) || ( character >= 'a' && character <= 'z' ) ||
                   ( character >= '0' && character <= '9' ) || others.find( character ) != std::string_view::npos;
        }

        // Reads one variable through the reader. A value that is not valid
        // text is a settings error too, since nothing can be checked in it.
        //
        std::optional<std::string>
        read_variable_text( const VariableReader& read_variable, const std::string_view variable )
        {
            try
            {
                return read_variable( variable );
            }
            catch ( const std::range_error& )
            {
                throw SettingsError( std::string( variable ) + ": the value is not valid text" );
            }
        }
    }  // namespace

    std::uint16_t parse_port( const std::string_view variable, const std::string_view value )
    {
        const std::string_view rule = "is not a port (1-65535)";

        if ( value.empty() )
        {
            throw SettingsError( broken_rule_message( variable, value, rule ) );
        }

        // Only the digits 0-9 are taken, one by one; the number stops
        // growing as soon as it passes the highest port, so a long row of
        // digits cannot overflow it.
        unsigned long number = 0;
        for ( const char character : value )
        {
            if ( character < '0' || character > '9' )
            {
                throw SettingsError( broken_rule_message( variable, value, rule ) );
            }

            if ( number <= highest_port )
            {
                number = number * 10 + static_cast<unsigned long>( character - '0' );
            }
        }

        if ( number < 1 || number > highest_port )
        {
            throw SettingsError( broken_rule_message( variable, value, rule ) );
        }

        return static_cast<std::uint16_t>( number );
    }

    std::size_t parse_max_stations( const std::string_view variable, const std::string_view value )
    {
        const std::string rule = "is not a number of stations (1-" + std::to_string( highest_max_stations ) + ")";

        if ( value.empty() )
        {
            throw SettingsError( broken_rule_message( variable, value, rule ) );
        }

        // As for the port: the digits one by one, and the number stops
        // growing once it passes the highest, so it cannot overflow.
        std::size_t number = 0;
        for ( const char character : value )
        {
            if ( character < '0' || character > '9' )
            {
                throw SettingsError( broken_rule_message( variable, value, rule ) );
            }

            if ( number <= highest_max_stations )
            {
                number = number * 10 + static_cast<std::size_t>( character - '0' );
            }
        }

        if ( number < 1 || number > highest_max_stations )
        {
            throw SettingsError( broken_rule_message( variable, value, rule ) );
        }

        return number;
    }

    std::string parse_admin_token( const std::string_view variable, const std::optional<std::string>& value )
    {
        const std::string name( variable );
        if ( !value )
        {
            throw SettingsError( name + " is not set; the service needs the administrator token" );
        }

        if ( value->empty() )
        {
            throw SettingsError( name + ": the value is empty; the service needs the administrator token" );
        }

        for ( const char character : *value )
        {
            if ( !is_token_character( character ) )
            {
                throw SettingsError(
                    name + ": the value has a character a token may not have; a token is made of A-Z, a-z, 0-9 "
                           "and - . _ ~ + / =" );
            }
        }

        return *value;
    }

    StationRuntimeKind parse_station_runtime( const std::string_view variable, const std::string_view value )
    {
        if ( value == "container" )
        {
            return StationRuntimeKind::container;
        }

        if ( value == "process" )
        {
#ifdef _WIN32
            return StationRuntimeKind::process;
#else
            throw SettingsError( broken_rule_message( variable, value, "runs the stations only on Windows" ) );
#endif
        }

        throw SettingsError( broken_rule_message( variable, value, "is not a station runtime (process, container)" ) );
    }

    std::filesystem::path
    parse_station_executable( const std::string_view variable, const std::optional<std::string>& value )
    {
        const std::string name( variable );
        const std::string need = "; the stations run as processes and need the path of ev-charging-station.exe";
        if ( !value )
        {
            throw SettingsError( name + " is not set" + need );
        }

        if ( value->empty() )
        {
            throw SettingsError( name + ": the value is empty" + need );
        }

        std::error_code error;
        const std::filesystem::path path = std::filesystem::absolute( infrastructure::path_from_utf8( *value ), error );
        if ( error || !std::filesystem::is_regular_file( path, error ) )
        {
            throw SettingsError( broken_rule_message( variable, *value, "is not a file" + need ) );
        }

        return path;
    }

    std::vector<std::string> parse_container_command( const std::string_view variable, const std::string_view value )
    {
        std::vector<std::string> words;
        std::size_t start = 0;
        while ( start < value.size() )
        {
            const std::size_t end = std::min( value.find( ' ', start ), value.size() );
            if ( end > start )
            {
                words.emplace_back( value.substr( start, end - start ) );
            }
            start = end + 1;
        }

        if ( words.empty() )
        {
            throw SettingsError( broken_rule_message(
                variable, value, "names no container command (for example podman, docker or sudo -n podman)" ) );
        }

        return words;
    }

    std::string parse_station_image( const std::string_view variable, const std::string_view value )
    {
        const std::string_view others = "._-/:@";
        const auto is_image_character = [others]( const char character )
        {
            return ( character >= 'A' && character <= 'Z' ) || ( character >= 'a' && character <= 'z' ) ||
                   ( character >= '0' && character <= '9' ) || others.find( character ) != std::string_view::npos;
        };

        if ( value.empty() || value.front() == '-' || !std::all_of( value.begin(), value.end(), is_image_character ) )
        {
            throw SettingsError( broken_rule_message(
                variable, value, "is not an image name (A-Z, a-z, 0-9 and . _ - / : @, not starting with -)" ) );
        }

        return std::string( value );
    }

    Settings read_settings( const VariableReader& read_variable )
    {
        Settings settings;

        const std::optional<std::string> port_text = read_variable_text( read_variable, port_variable );
        if ( port_text )
        {
            settings.port = parse_port( port_variable, *port_text );
            settings.port_is_default = false;
        }

        settings.admin_token =
            parse_admin_token( admin_token_variable, read_variable_text( read_variable, admin_token_variable ) );

        const std::optional<std::string> max_stations_text = read_variable_text( read_variable, max_stations_variable );
        if ( max_stations_text )
        {
            settings.max_stations = parse_max_stations( max_stations_variable, *max_stations_text );
            settings.max_stations_is_default = false;
        }

        const std::optional<std::string> runtime_text = read_variable_text( read_variable, station_runtime_variable );
        if ( runtime_text )
        {
            settings.station_runtime = parse_station_runtime( station_runtime_variable, *runtime_text );
            settings.station_runtime_is_default = false;
        }

        if ( settings.station_runtime == StationRuntimeKind::process )
        {
            settings.station_executable = parse_station_executable(
                station_executable_variable, read_variable_text( read_variable, station_executable_variable ) );
        }

        if ( settings.station_runtime == StationRuntimeKind::container )
        {
            const std::optional<std::string> command_text =
                read_variable_text( read_variable, container_command_variable );
            if ( command_text )
            {
                settings.container_command = parse_container_command( container_command_variable, *command_text );
                settings.container_command_is_default = false;
            }

            const std::optional<std::string> image_text = read_variable_text( read_variable, station_image_variable );
            if ( image_text )
            {
                settings.station_image = parse_station_image( station_image_variable, *image_text );
                settings.station_image_is_default = false;
            }
        }

        return settings;
    }

    Settings read_settings_from_environment()
    {
        return read_settings(
            []( const std::string_view name )
            {
                return text::environment_variable( name );
            } );
    }

    std::string describe_settings( const Settings& settings )
    {
        std::string text( port_variable );
        text += '=';
        text += std::to_string( settings.port );
        if ( settings.port_is_default )
        {
            text += " (default)";
        }
        text += '\n';

        text += admin_token_variable;
        text += "=<hidden>\n";

        text += max_stations_variable;
        text += '=';
        text += std::to_string( settings.max_stations );
        text += settings.max_stations_is_default ? " (default)\n" : "\n";

        text += station_runtime_variable;
        text += settings.station_runtime == StationRuntimeKind::process ? "=process" : "=container";
        if ( settings.station_runtime_is_default )
        {
            text += " (default)";
        }
        text += '\n';

        if ( settings.station_runtime == StationRuntimeKind::process )
        {
            text += station_executable_variable;
            text += '=';
            text += infrastructure::path_to_utf8( settings.station_executable );
            text += '\n';
        }

        if ( settings.station_runtime == StationRuntimeKind::container )
        {
            text += container_command_variable;
            text += '=';
            for ( std::size_t index = 0; index < settings.container_command.size(); ++index )
            {
                text += ( index == 0 ? "" : " " ) + settings.container_command[index];
            }
            text += settings.container_command_is_default ? " (default)\n" : "\n";

            text += station_image_variable;
            text += '=';
            text += settings.station_image;
            text += settings.station_image_is_default ? " (default)\n" : "\n";
        }

        return text;
    }
}  // namespace ev_charging::composition
