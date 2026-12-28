#pragma once

// Reads the profile of the station from the text of EVC_STATION_PROFILE:
// the same JSON object as a profile file of the service, for example
//
//   {"schema_version": 1, "id": "ac-22-type2", "title": "AC 22 kW",
//    "current": "ac", "max_station_power_kw": 44, "protocol": "ocpp1.6",
//    "connectors": [{"id": 1, "type": "type2", "max_power_kw": 22},
//                   {"id": 2, "type": "type2", "max_power_kw": 22}]}
//
//   text --> UTF-8? JSON object? schema version? fields? rules of domain?
//
// The station reads no files: the whole profile comes in this one
// variable. A field that this version does not know is ignored, as in a
// profile file.
//

#include "domain/station_profile.h"

#include <stdexcept>
#include <string_view>

namespace ev_charging::station
{
    // The version of the format of a profile that this program reads, the
    // field "schema_version"; the same as the profile files of the service.
    //
    constexpr int profile_schema_version = 1;

    // A profile that cannot be used. what() is the message for a person,
    // in UTF-8, and names the field when one field is wrong:
    //
    //   connectors[0].max_power_kw: 0 is not above zero
    //
    class ProfileTextError : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    // Reads a profile from its JSON text and checks it with the rules of a
    // profile. Throws ProfileTextError when the text is not UTF-8 or not a
    // JSON object, when the schema version is not profile_schema_version,
    // when a field is missing or of another type, or when the profile
    // breaks a rule.
    //
    domain::StationProfile read_profile_text( std::string_view text );
}  // namespace ev_charging::station
