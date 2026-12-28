#pragma once

// The settings of one station. The service passes them as environment
// variables when it starts the program, so the program is the same as a
// process on Windows and in a container on Linux:
//
//   EVC_STATION_ID       st-7f3a        the id the service gave the station
//   EVC_SERVICE_URL      ws://host:8080/stations/st-7f3a/connection
//   EVC_STATION_TOKEN    <secret>       the password of the station
//   EVC_STATION_PROFILE  {"schema_version": 1, "id": "ac-22-type2", ...}
//
// Every variable must be set and not empty. They are read and checked
// once, before the station connects, so a wrong value stops the program at
// once with a message that names the variable, for example
//
//   EVC_STATION_ID is not set; the station needs the id the service gave it
//
// The token is a secret: no message and no log line shows its value.
//

#include "domain/station_profile.h"

#include <cstddef>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace ev_charging::station
{
    // The names of the variables.
    //
    constexpr std::string_view station_id_variable = "EVC_STATION_ID";
    constexpr std::string_view service_url_variable = "EVC_SERVICE_URL";
    constexpr std::string_view station_token_variable = "EVC_STATION_TOKEN";
    constexpr std::string_view station_profile_variable = "EVC_STATION_PROFILE";

    // The longest station id, in characters.
    //
    constexpr std::size_t longest_station_id = 32;

    // The longest profile in EVC_STATION_PROFILE, in characters. Windows
    // keeps an environment variable of at most 32 767 characters; a
    // profile is far smaller, and a longer value is refused on every
    // system, so a profile that works on Linux works on Windows too.
    //
    constexpr std::size_t longest_profile_text = 32767;

    // The settings of the station, all checked.
    //
    struct StationSettings
    {
        std::string station_id;          // "st-7f3a": a-z, 0-9 and "-", 1 to 32 characters
        std::string service_url;         // "ws://...": where the station connects
        std::string token;               // The password of the station: never empty, never shown
        domain::StationProfile profile;  // The type of the station, with the protocol it speaks
    };

    // A setting that is wrong. what() is the message for a person, in
    // UTF-8: the variable and what is wrong with it, never the token.
    //
    class SettingsError : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    // Gives the value of one environment variable by its name, or nothing
    // when the variable is not set. The program reads the real
    // environment; the tests give their own values. May throw
    // std::range_error when the value is not valid text.
    //
    using VariableReader = std::function<std::optional<std::string>( std::string_view name )>;

    // Reads and checks every setting through the given reader, in the
    // order of the table above. Throws SettingsError for the first setting
    // that is wrong.
    //
    StationSettings read_station_settings( const VariableReader& read_variable );

    // Reads and checks every setting from the environment of the process.
    //
    StationSettings read_station_settings_from_environment();
}  // namespace ev_charging::station
