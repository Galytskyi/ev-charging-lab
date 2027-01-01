#pragma once

// The settings of the service. They come from environment variables and
// are read and checked once, before the service starts, so a wrong value
// stops the program at once with a message that names the variable, the
// value and the rule, for example
//
//   EVC_PORT: "80800" is not a port (1-65535)
//
// A variable that is not set takes its default, such as 8080 for EVC_PORT
// and 20 for EVC_MAX_STATIONS; EVC_ADMIN_TOKEN has none and must be set,
// and EVC_STATION_EXECUTABLE must be set when the stations run as
// processes. EVC_CONTAINER_COMMAND and EVC_STATION_IMAGE are read only
// when the stations run as containers. A variable that is set to an empty
// value is an error, not the default: an empty value is most often a
// mistake in a script, and taking the default for it in silence would
// hide that mistake.
//
// The administrator token is a secret: no message, no log line and no
// output of --check-config shows its value.
//

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace ev_charging::composition
{
    // The name of the variable that holds the port of the service.
    //
    constexpr std::string_view port_variable = "EVC_PORT";

    // The port the service listens on when EVC_PORT is not set.
    //
    constexpr std::uint16_t default_port = 8080;

    // The name of the variable that holds the administrator token, which
    // every request to a /v1/ route must carry.
    //
    constexpr std::string_view admin_token_variable = "EVC_ADMIN_TOKEN";

    // The name of the variable that holds the most stations the service
    // runs at once, the number when the variable is not set, and the
    // highest number it may be. A station is a process or a container of
    // its own, so a thousand is far above what one host runs well, and
    // far below the 65 536 ids a station may have. The HTTP server gets
    // one worker thread more for each station, as the connection of a
    // station keeps its thread for as long as it lives.
    //
    constexpr std::string_view max_stations_variable = "EVC_MAX_STATIONS";
    constexpr std::size_t default_max_stations = 20;
    constexpr std::size_t highest_max_stations = 1000;

    // The name of the variable that picks how the stations run.
    //
    constexpr std::string_view station_runtime_variable = "EVC_STATION_RUNTIME";

    // The name of the variable that holds the path of the station program
    // when the stations run as processes.
    //
    constexpr std::string_view station_executable_variable = "EVC_STATION_EXECUTABLE";

    // The name of the variable that holds the container command, podman or
    // docker, when the stations run as containers, and the command when the
    // variable is not set.
    //
    constexpr std::string_view container_command_variable = "EVC_CONTAINER_COMMAND";
    constexpr std::string_view default_container_command = "podman";

    // The name of the variable that holds the image of the station
    // containers, and the image when the variable is not set.
    //
    constexpr std::string_view station_image_variable = "EVC_STATION_IMAGE";
    constexpr std::string_view default_station_image = "ev-charging-station:dev";

    // How the stations run, the values of EVC_STATION_RUNTIME.
    //
    enum class StationRuntimeKind
    {
        process,   // "process": each station is a process of ev-charging-station.exe; Windows only
        container  // "container": each station is a container of the station image
    };

    // The runtime when EVC_STATION_RUNTIME is not set: processes on
    // Windows, containers elsewhere.
    //
#ifdef _WIN32
    constexpr StationRuntimeKind default_station_runtime = StationRuntimeKind::process;
#else
    constexpr StationRuntimeKind default_station_runtime = StationRuntimeKind::container;
#endif

    // The settings of the service, all checked.
    //
    struct Settings
    {
        std::uint16_t port = default_port;                // Port of the API, the page and MCP: 1 to 65535
        bool port_is_default = true;                      // True when EVC_PORT is not set and the port is the default
        std::string admin_token;                          // The administrator token: never empty, never shown
        std::size_t max_stations = default_max_stations;  // The most stations at once: 1 to highest_max_stations
        bool max_stations_is_default = true;              // True when EVC_MAX_STATIONS is not set
        StationRuntimeKind station_runtime = default_station_runtime;  // How the stations run
        bool station_runtime_is_default = true;                        // True when EVC_STATION_RUNTIME is not set
        std::filesystem::path station_executable;  // For "process": the full path of a file that exists
        std::vector<std::string> container_command{
            std::string( default_container_command ) };      // For "container": its words
        bool container_command_is_default = true;            // True when EVC_CONTAINER_COMMAND is not set
        std::string station_image{ default_station_image };  // For "container": the image of the stations
        bool station_image_is_default = true;                // True when EVC_STATION_IMAGE is not set
    };

    // A setting that is wrong. what() is the message for a person, in UTF-8:
    // the variable, its value as it was given and the rule it breaks.
    //
    class SettingsError : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    // Gives the value of one environment variable by its name, or nothing
    // when the variable is not set. The service reads the real environment;
    // the tests give their own values without changing it. May throw
    // std::range_error when the value is not valid text.
    //
    using VariableReader = std::function<std::optional<std::string>( std::string_view name )>;

    // Reads and checks every setting through the given reader. Throws
    // SettingsError for the first setting that is wrong.
    //
    Settings read_settings( const VariableReader& read_variable );

    // Reads and checks every setting from the environment of the process.
    // Throws SettingsError for the first setting that is wrong.
    //
    Settings read_settings_from_environment();

    // Turns the value of a port variable into the port. The value must be a
    // whole number from 1 to 65535 written in the digits 0-9 alone: no sign,
    // no spaces, nothing else. Throws SettingsError otherwise; the message
    // names the variable and the value.
    //
    std::uint16_t parse_port( std::string_view variable, std::string_view value );

    // Checks the value of the token variable and gives it back. The token
    // must be set and not empty, and made of the characters a token in the
    // header Authorization may have: A-Z, a-z, 0-9 and - . _ ~ + / =.
    // Throws SettingsError otherwise; the message names the variable and
    // the rule, never the value.
    //
    std::string parse_admin_token( std::string_view variable, const std::optional<std::string>& value );

    // Turns the value of the variable of the most stations into the
    // number. The value must be a whole number from 1 to
    // highest_max_stations written in the digits 0-9 alone. Throws
    // SettingsError otherwise; the message names the variable and the
    // value.
    //
    std::size_t parse_max_stations( std::string_view variable, std::string_view value );

    // Turns the value of the runtime variable into the runtime: "process"
    // or "container", in lower case. "process" is taken only on Windows.
    // Throws SettingsError otherwise; the message names the variable and
    // the value.
    //
    StationRuntimeKind parse_station_runtime( std::string_view variable, std::string_view value );

    // Checks the value of the variable of the station program and gives
    // its full path: it must be set, not empty, and the path of a file
    // that exists; a relative path is taken from the current folder.
    // Throws SettingsError otherwise; the message names the variable and
    // the value.
    //
    std::filesystem::path
    parse_station_executable( std::string_view variable, const std::optional<std::string>& value );

    // Splits the value of the variable of the container command on spaces
    // into its words: "podman", "docker" or "sudo -n podman". Each word is
    // passed to the system as it is, never through a shell. Throws
    // SettingsError when the value holds no word; the message names the
    // variable and the value.
    //
    std::vector<std::string> parse_container_command( std::string_view variable, std::string_view value );

    // Checks the value of the variable of the station image and gives it
    // back: a name such as "ev-charging-station:dev" or
    // "localhost/ev-charging-station:0.2.0", made of A-Z, a-z, 0-9 and
    // . _ - / : @, that does not start with "-", so it cannot become an
    // option of the container command. Throws SettingsError otherwise; the
    // message names the variable and the value.
    //
    std::string parse_station_image( std::string_view variable, std::string_view value );

    // The settings as --check-config prints them: one line per setting,
    // "NAME=value", with " (default)" after a value that is the default
    // because the variable is not set, and "<hidden>" for the value of the
    // token. The path of the station program is printed only for the
    // runtime "process", the container command and the image only for
    // "container". Each line ends with a line break.
    //
    std::string describe_settings( const Settings& settings );
}  // namespace ev_charging::composition
