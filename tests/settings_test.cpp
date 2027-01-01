// Tests that the settings of the service are read and checked: EVC_PORT
// takes its default when it is not set, takes every whole number from 1 to
// 65535, and refuses the rest with a message that names the variable, the
// value and the rule. EVC_ADMIN_TOKEN must be set, and no message or
// description shows its value. EVC_STATION_RUNTIME is process or
// container, and for process EVC_STATION_EXECUTABLE must name a file that
// exists; for container EVC_CONTAINER_COMMAND is split into its words and
// EVC_STATION_IMAGE is a name that cannot become an option.
//
// The tests give the values through their own reader, so the environment of
// the test program is not changed.
//

#include "composition/settings.h"
#include "infrastructure/paths.h"

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    using ev_charging::composition::describe_settings;
    using ev_charging::composition::parse_port;
    using ev_charging::composition::read_settings;
    using ev_charging::composition::Settings;
    using ev_charging::composition::SettingsError;
    using ev_charging::composition::VariableReader;

    // The variables a reader knows.
    //
    using Variables = std::map<std::string, std::string, std::less<>>;

    // The administrator token the readers give, unless a test sets another.
    //
    const std::string test_token = "test-admin-token";  // evc: not a secret

    // A reader that knows only the variables given to it.
    //
    VariableReader bare_reader_of( const Variables& variables )
    {
        return [variables]( const std::string_view name ) -> std::optional<std::string>
        {
            const auto found = variables.find( name );
            if ( found == variables.end() )
            {
                return std::nullopt;
            }

            return found->second;
        };
    }

    // The path of a file that stands in for the station program: an
    // empty file in the temporary folder of the system, made at the first
    // call. As text, in UTF-8.
    //
    std::string station_program()
    {
        static const std::filesystem::path path = []()
        {
            const std::filesystem::path folder = std::filesystem::temp_directory_path() / "evc-settings-test";
            std::filesystem::create_directories( folder );
            const std::filesystem::path file = folder / "ev-charging-station.exe";
            std::ofstream( file, std::ios::binary ).flush();

            return file;
        }();

        return ev_charging::infrastructure::path_to_utf8( path );
    }

    // A reader that knows the variables given to it and, unless they set
    // them, EVC_ADMIN_TOKEN with the test token and EVC_STATION_EXECUTABLE
    // with the path of the station program, which every reading needs on
    // Windows.
    //
    VariableReader reader_of( Variables variables )
    {
        variables.emplace( "EVC_ADMIN_TOKEN", test_token );
        variables.emplace( "EVC_STATION_EXECUTABLE", station_program() );

        return bare_reader_of( variables );
    }

    // The message of the error that reading the settings with these
    // variables gives, or a note that there was no error.
    //
    std::string settings_error( const VariableReader& reader )
    {
        try
        {
            read_settings( reader );
        }
        catch ( const SettingsError& error )
        {
            return error.what();
        }

        return "no error";
    }

    // The message of the error that reading EVC_PORT with this value gives,
    // or a note that there was no error.
    //
    std::string port_error( const std::string& value )
    {
        try
        {
            read_settings( reader_of( { { "EVC_PORT", value } } ) );
        }
        catch ( const SettingsError& error )
        {
            return error.what();
        }

        return "no error";
    }

    // Without EVC_PORT the port is 8080, and the settings say it is the
    // default.
    //
    TEST( Settings, TakesPort8080WhenThePortIsNotSet )
    {
        const Settings settings = read_settings( reader_of( {} ) );

        EXPECT_EQ( settings.port, 8080 );
        EXPECT_TRUE( settings.port_is_default );
    }

    // A port that is set is taken as it is.
    //
    TEST( Settings, TakesThePortThatIsSet )
    {
        const Settings settings = read_settings( reader_of( { { "EVC_PORT", "9090" } } ) );

        EXPECT_EQ( settings.port, 9090 );
        EXPECT_FALSE( settings.port_is_default );
    }

    // The lowest and the highest port are taken.
    //
    TEST( Settings, TakesTheLowestAndTheHighestPort )
    {
        EXPECT_EQ( parse_port( "EVC_PORT", "1" ), 1 );
        EXPECT_EQ( parse_port( "EVC_PORT", "65535" ), 65535 );
    }

    // Leading zeros do not change the number.
    //
    TEST( Settings, TakesAPortWithLeadingZeros )
    {
        EXPECT_EQ( parse_port( "EVC_PORT", "08080" ), 8080 );
    }

    // Port 0 and the numbers above 65535 are refused, and the message names
    // the variable, the value and the rule.
    //
    TEST( Settings, RefusesAPortOutsideOneTo65535 )
    {
        EXPECT_EQ( port_error( "0" ), R"(EVC_PORT: "0" is not a port (1-65535))" );
        EXPECT_EQ( port_error( "65536" ), R"(EVC_PORT: "65536" is not a port (1-65535))" );
        EXPECT_EQ( port_error( "80800" ), R"(EVC_PORT: "80800" is not a port (1-65535))" );
    }

    // A number far too long for any integer type is refused, not wrapped
    // around into a valid port.
    //
    TEST( Settings, RefusesANumberTooLongForAnyIntegerType )
    {
        const std::string value = "1844674407370955161718446744073709551617";

        EXPECT_EQ( port_error( value ), "EVC_PORT: \"" + value + "\" is not a port (1-65535)" );
    }

    // Text that is not a number is refused: letters, a sign, a fraction.
    //
    TEST( Settings, RefusesAPortThatIsNotANumber )
    {
        EXPECT_EQ( port_error( "abc" ), R"(EVC_PORT: "abc" is not a port (1-65535))" );
        EXPECT_EQ( port_error( "+8080" ), R"(EVC_PORT: "+8080" is not a port (1-65535))" );
        EXPECT_EQ( port_error( "-1" ), R"(EVC_PORT: "-1" is not a port (1-65535))" );
        EXPECT_EQ( port_error( "80.80" ), R"(EVC_PORT: "80.80" is not a port (1-65535))" );
    }

    // An empty value is an error, not the default.
    //
    TEST( Settings, RefusesAnEmptyPort )
    {
        EXPECT_EQ( port_error( "" ), R"(EVC_PORT: "" is not a port (1-65535))" );
    }

    // Spaces around the number are not trimmed: the value is refused, and
    // the quotes in the message show the spaces.
    //
    TEST( Settings, RefusesAPortWithSpaces )
    {
        EXPECT_EQ( port_error( " 8080" ), R"(EVC_PORT: " 8080" is not a port (1-65535))" );
        EXPECT_EQ( port_error( "8080 " ), R"(EVC_PORT: "8080 " is not a port (1-65535))" );
        EXPECT_EQ( port_error( "80 80" ), R"(EVC_PORT: "80 80" is not a port (1-65535))" );
    }

    // Ukrainian, Russian and French letters, an emoji and digits of other
    // scripts are refused, and the message keeps the value as it was
    // given, in UTF-8.
    //
    TEST( Settings, RefusesAPortWithLettersOutsideAscii )
    {
        EXPECT_EQ( port_error( "Київ" ), R"(EVC_PORT: "Київ" is not a port (1-65535))" );
        EXPECT_EQ( port_error( "Подъезд" ), R"(EVC_PORT: "Подъезд" is not a port (1-65535))" );
        EXPECT_EQ( port_error( "Crème" ), R"(EVC_PORT: "Crème" is not a port (1-65535))" );
        EXPECT_EQ( port_error( "8080🔌" ), R"(EVC_PORT: "8080🔌" is not a port (1-65535))" );
        EXPECT_EQ( port_error( "८०८०" ), R"(EVC_PORT: "८०८०" is not a port (1-65535))" );
        EXPECT_EQ( port_error( "８０８０" ), R"(EVC_PORT: "８０８０" is not a port (1-65535))" );
    }

    // A value that is not valid text is a settings error that names the
    // variable.
    //
    TEST( Settings, RefusesAValueThatIsNotValidText )
    {
        const VariableReader broken_reader = []( std::string_view ) -> std::optional<std::string>
        {
            throw std::range_error( "not valid UTF-16" );
        };

        try
        {
            read_settings( broken_reader );
            FAIL() << "the settings were read";
        }
        catch ( const SettingsError& error )
        {
            EXPECT_STREQ( error.what(), "EVC_PORT: the value is not valid text" );
        }
    }

    // The message of the error that reading EVC_MAX_STATIONS with this
    // value gives, or a note that there was no error.
    //
    std::string max_stations_error( const std::string& value )
    {
        try
        {
            read_settings( reader_of( { { "EVC_MAX_STATIONS", value } } ) );
        }
        catch ( const SettingsError& error )
        {
            return error.what();
        }

        return "no error";
    }

    // Without EVC_MAX_STATIONS the service runs at most 20 stations; a
    // whole number from 1 to 1000 is taken.
    //
    TEST( Settings, TakesTwentyStationsOrTheNumberThatIsSet )
    {
        const Settings settings = read_settings( reader_of( {} ) );
        EXPECT_EQ( settings.max_stations, 20U );
        EXPECT_TRUE( settings.max_stations_is_default );

        const Settings two = read_settings( reader_of( { { "EVC_MAX_STATIONS", "2" } } ) );
        EXPECT_EQ( two.max_stations, 2U );
        EXPECT_FALSE( two.max_stations_is_default );
        EXPECT_EQ( read_settings( reader_of( { { "EVC_MAX_STATIONS", "1" } } ) ).max_stations, 1U );
        EXPECT_EQ( read_settings( reader_of( { { "EVC_MAX_STATIONS", "1000" } } ) ).max_stations, 1000U );
    }

    // 0, a number above 1000, a sign, a fraction, a space, letters and an
    // empty value are refused, and the message names the variable.
    //
    TEST( Settings, RefusesANumberOfStationsThatIsNotOneTo1000 )
    {
        EXPECT_EQ( max_stations_error( "0" ), R"(EVC_MAX_STATIONS: "0" is not a number of stations (1-1000))" );
        EXPECT_EQ( max_stations_error( "1001" ), R"(EVC_MAX_STATIONS: "1001" is not a number of stations (1-1000))" );
        for ( const std::string value : { "-1", "+5", "2.5", " 5", "five", "", "99999999999999999999999", "٥" } )
        {
            EXPECT_EQ(
                max_stations_error( value ),
                "EVC_MAX_STATIONS: \"" + value + "\" is not a number of stations (1-1000)" )
                << value;
        }
    }

    // --check-config prints each setting as NAME=value and marks a default.
    //
    TEST( Settings, DescribesEachSettingOnALineOfItsOwn )
    {
#ifdef _WIN32
        const std::string runtime_lines =
            "EVC_STATION_RUNTIME=process (default)\nEVC_STATION_EXECUTABLE=" + station_program() + "\n";
#else
        const std::string runtime_lines = "EVC_STATION_RUNTIME=container (default)\n"
                                          "EVC_CONTAINER_COMMAND=podman (default)\n"
                                          "EVC_STATION_IMAGE=ev-charging-station:dev (default)\n";
#endif
        EXPECT_EQ(
            describe_settings( read_settings( reader_of( {} ) ) ),
            "EVC_PORT=8080 (default)\nEVC_ADMIN_TOKEN=<hidden>\nEVC_MAX_STATIONS=20 (default)\n" + runtime_lines );
        EXPECT_EQ(
            describe_settings( read_settings( reader_of( { { "EVC_PORT", "9090" }, { "EVC_MAX_STATIONS", "3" } } ) ) ),
            "EVC_PORT=9090\nEVC_ADMIN_TOKEN=<hidden>\nEVC_MAX_STATIONS=3\n" + runtime_lines );
        EXPECT_EQ(
            describe_settings( read_settings( reader_of( { { "EVC_STATION_RUNTIME", "container" } } ) ) ),
            "EVC_PORT=8080 (default)\nEVC_ADMIN_TOKEN=<hidden>\nEVC_MAX_STATIONS=20 (default)\n"
            "EVC_STATION_RUNTIME=container\n"
            "EVC_CONTAINER_COMMAND=podman (default)\nEVC_STATION_IMAGE=ev-charging-station:dev (default)\n" );
        EXPECT_EQ(
            describe_settings( read_settings( reader_of(
                { { "EVC_STATION_RUNTIME", "container" },
                  { "EVC_CONTAINER_COMMAND", "sudo -n podman" },
                  { "EVC_STATION_IMAGE", "localhost/ev-charging-station:0.2.0" } } ) ) ),
            "EVC_PORT=8080 (default)\nEVC_ADMIN_TOKEN=<hidden>\nEVC_MAX_STATIONS=20 (default)\n"
            "EVC_STATION_RUNTIME=container\n"
            "EVC_CONTAINER_COMMAND=sudo -n podman\nEVC_STATION_IMAGE=localhost/ev-charging-station:0.2.0\n" );
    }

    // The container command is split on spaces into its words, however
    // many spaces stand between them; a value without a word is refused.
    //
    TEST( Settings, SplitsTheContainerCommandIntoItsWords )
    {
        const Settings settings = read_settings( reader_of(
            { { "EVC_STATION_RUNTIME", "container" }, { "EVC_CONTAINER_COMMAND", "  sudo  -n podman " } } ) );
        EXPECT_EQ( settings.container_command, ( std::vector<std::string>{ "sudo", "-n", "podman" } ) );
        EXPECT_FALSE( settings.container_command_is_default );

        const Settings default_settings = read_settings( reader_of( { { "EVC_STATION_RUNTIME", "container" } } ) );
        EXPECT_EQ( default_settings.container_command, std::vector<std::string>{ "podman" } );
        EXPECT_TRUE( default_settings.container_command_is_default );

        EXPECT_EQ(
            settings_error(
                reader_of( { { "EVC_STATION_RUNTIME", "container" }, { "EVC_CONTAINER_COMMAND", "   " } } ) ),
            R"(EVC_CONTAINER_COMMAND: "   " names no container command (for example podman, docker or sudo -n podman))" );
    }

    // The image is a name of an image alone: nothing that the container
    // command could take for an option or for more than one argument.
    //
    TEST( Settings, TakesAnImageNameAndRefusesWhatCouldBeAnOption )
    {
        const Settings settings = read_settings( reader_of(
            { { "EVC_STATION_RUNTIME", "container" },
              { "EVC_STATION_IMAGE", "registry.local:5000/evc/station@sha256:ab12" } } ) );
        EXPECT_EQ( settings.station_image, "registry.local:5000/evc/station@sha256:ab12" );
        EXPECT_FALSE( settings.station_image_is_default );

        const std::string rule = "is not an image name (A-Z, a-z, 0-9 and . _ - / : @, not starting with -)";
        for ( const std::string image : { "--privileged", "ev station", "ev-charging-station:dev;rm", "Crème", "" } )
        {
            EXPECT_EQ(
                settings_error(
                    reader_of( { { "EVC_STATION_RUNTIME", "container" }, { "EVC_STATION_IMAGE", image } } ) ),
                "EVC_STATION_IMAGE: \"" + image + "\" " + rule );
        }
    }

    // The runtime that is set is taken; one that is not known, also in
    // other letters, is refused with the value and the two runtimes.
    //
    TEST( Settings, TakesAKnownStationRuntimeAndRefusesTheRest )
    {
        const Settings settings = read_settings( reader_of( { { "EVC_STATION_RUNTIME", "container" } } ) );
        EXPECT_EQ( settings.station_runtime, ev_charging::composition::StationRuntimeKind::container );
        EXPECT_FALSE( settings.station_runtime_is_default );

        EXPECT_EQ(
            settings_error( reader_of( { { "EVC_STATION_RUNTIME", "proces" } } ) ),
            R"(EVC_STATION_RUNTIME: "proces" is not a station runtime (process, container))" );
        EXPECT_EQ(
            settings_error( reader_of( { { "EVC_STATION_RUNTIME", "Container" } } ) ),
            R"(EVC_STATION_RUNTIME: "Container" is not a station runtime (process, container))" );
        EXPECT_EQ(
            settings_error( reader_of( { { "EVC_STATION_RUNTIME", "" } } ) ),
            R"(EVC_STATION_RUNTIME: "" is not a station runtime (process, container))" );
    }

#ifdef _WIN32
    // For processes the path of the station program is taken as a full
    // path; a program that is not set, empty, not there or a folder is
    // refused with the name of the variable.
    //
    TEST( Settings, NeedsTheStationProgramForProcesses )
    {
        const Settings settings = read_settings( reader_of( { { "EVC_STATION_RUNTIME", "process" } } ) );
        EXPECT_EQ( settings.station_runtime, ev_charging::composition::StationRuntimeKind::process );
        EXPECT_EQ( ev_charging::infrastructure::path_to_utf8( settings.station_executable ), station_program() );

        const std::string need = "; the stations run as processes and need the path of ev-charging-station.exe";
        EXPECT_EQ(
            settings_error( bare_reader_of( { { "EVC_ADMIN_TOKEN", test_token } } ) ),
            "EVC_STATION_EXECUTABLE is not set" + need );
        EXPECT_EQ(
            settings_error( reader_of( { { "EVC_STATION_EXECUTABLE", "" } } ) ),
            "EVC_STATION_EXECUTABLE: the value is empty" + need );

        const std::string missing = station_program() + ".missing";
        EXPECT_EQ(
            settings_error( reader_of( { { "EVC_STATION_EXECUTABLE", missing } } ) ),
            "EVC_STATION_EXECUTABLE: \"" + missing + "\" is not a file" + need );

        const std::string folder = ev_charging::infrastructure::path_to_utf8( std::filesystem::temp_directory_path() );
        EXPECT_EQ(
            settings_error( reader_of( { { "EVC_STATION_EXECUTABLE", folder } } ) ),
            "EVC_STATION_EXECUTABLE: \"" + folder + "\" is not a file" + need );
    }
#else
    // Processes are a runtime of Windows alone.
    //
    TEST( Settings, RefusesTheProcessRuntimeOutsideWindows )
    {
        EXPECT_EQ(
            settings_error( reader_of( { { "EVC_STATION_RUNTIME", "process" } } ) ),
            R"(EVC_STATION_RUNTIME: "process" runs the stations only on Windows)" );
    }
#endif

    // The token that is set is taken as it is, every character a token
    // may have in it.
    //
    TEST( Settings, TakesTheAdministratorTokenThatIsSet )
    {
        const std::string token = "AZaz09-._~+/=";  // evc: not a secret

        EXPECT_EQ( read_settings( reader_of( { { "EVC_ADMIN_TOKEN", token } } ) ).admin_token, token );
    }

    // Without EVC_ADMIN_TOKEN the settings are refused: the token has no
    // default.
    //
    TEST( Settings, RefusesAMissingAdministratorToken )
    {
        EXPECT_EQ(
            settings_error( bare_reader_of( {} ) ),
            "EVC_ADMIN_TOKEN is not set; the service needs the administrator token" );
    }

    // An empty token is refused, not taken as no token.
    //
    TEST( Settings, RefusesAnEmptyAdministratorToken )
    {
        EXPECT_EQ(
            settings_error( reader_of( { { "EVC_ADMIN_TOKEN", "" } } ) ),
            "EVC_ADMIN_TOKEN: the value is empty; the service needs the administrator token" );
    }

    // A token with a space, a colon, a letter outside ASCII or an emoji is
    // refused, and the message does not show the value.
    //
    TEST( Settings, RefusesATokenWithACharacterATokenMayNotHave )
    {
        const std::string rule =
            "EVC_ADMIN_TOKEN: the value has a character a token may not have; a token is made of A-Z, a-z, 0-9 and "
            "- . _ ~ + / =";
        const std::vector<std::string> wrong_tokens = { "secret token", "user:secret", "Київ-token", "token🔌" };
        for ( const std::string& token : wrong_tokens )
        {
            const std::string message = settings_error( reader_of( { { "EVC_ADMIN_TOKEN", token } } ) );
            EXPECT_EQ( message, rule ) << token;
            EXPECT_EQ( message.find( token ), std::string::npos ) << token;
        }
    }
}  // namespace
