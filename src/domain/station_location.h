#pragma once

// The place of a station on the map, and its rules. The administrator
// gives it when the station is started; the map of the page shows the
// station there.
//
//   latitude    -90 to 90 degrees, north positive: 50.4501 is Kyiv
//   longitude   -180 to 180 degrees, east positive: 30.5234 is Kyiv
//   address     optional text for people, "вул. Хрещатик, 1, Київ",
//               up to 200 characters (Unicode code points, not bytes)
//
// The rules only read the values; they never change them, so the place a
// station shows is the place it was given.
//

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace ev_charging::domain
{
    // The range of a latitude and of a longitude, in degrees.
    //
    constexpr double lowest_latitude = -90.0;
    constexpr double highest_latitude = 90.0;
    constexpr double lowest_longitude = -180.0;
    constexpr double highest_longitude = 180.0;

    // The longest address, in characters: an emoji such as "🔌" is one
    // character, though it takes 4 bytes of UTF-8.
    //
    constexpr std::size_t longest_address = 200;

    // The place of a station.
    //
    struct StationLocation
    {
        double latitude = 0.0;               // Degrees, lowest_latitude to highest_latitude
        double longitude = 0.0;              // Degrees, lowest_longitude to highest_longitude
        std::optional<std::string> address;  // UTF-8 text for people; none when it was not given
    };

    // The first rule a place breaks, in the order the rules are checked.
    //
    enum class LocationProblem
    {
        none,                    // The place keeps every rule
        latitude_out_of_range,   // The latitude is not a number from -90 to 90
        longitude_out_of_range,  // The longitude is not a number from -180 to 180
        address_not_utf8,        // The address is not valid UTF-8
        address_too_long,        // The address has more than longest_address characters
        address_has_control      // The address holds a control character: U+0000-U+001F or U+007F-U+009F
    };

    // Checks the place against its rules, in the order of LocationProblem,
    // and gives the first rule it breaks, or none. A number that is not a
    // number (NaN) is out of every range.
    //
    LocationProblem check_location( const StationLocation& location );

    // True when the text holds a control character: a line break, a tab,
    // U+0000 and the other characters below U+0020, U+007F, or one of the
    // control characters U+0080 to U+009F. The text must be valid UTF-8.
    //
    bool has_control_character( std::string_view text );
}  // namespace ev_charging::domain
