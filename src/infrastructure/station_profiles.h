#pragma once

// Reading the station profiles from their folder: one JSON file per type
// of station, for example profiles/dc-150-ccs2.json:
//
//   {
//     "schema_version": 1,
//     "id": "dc-150-ccs2",
//     "title": "DC fast charger, 2 × CCS2, 150 kW shared",
//     "current": "dc",
//     "max_station_power_kw": 150,
//     "protocol": "ocpp2.0.1",
//     "connectors": [
//       { "id": 1, "type": "ccs2", "max_power_kw": 150 },
//       { "id": 2, "type": "ccs2", "max_power_kw": 150 }
//     ]
//   }
//
//   folder --> every *.json file --> bytes --> UTF-8? JSON? fields? rules?
//          --> id = file name? --> no id twice --> profiles in a fixed order
//
// Every file must pass, or nothing is read: a broken profile would break
// every station of its type later, so it stops the service at startup
// with a message that names the file and the field. A field that this
// version does not know is ignored, so a new optional field keeps the
// format version.
//

#include "domain/station_profile.h"

#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace ev_charging::infrastructure
{
    // The version of the format of profile files this service reads, the
    // field "schema_version". A file of another version is refused.
    //
    constexpr int profile_schema_version = 1;

    // A profile file or the folder of profiles that cannot be used.
    // what() is the message for a person, in UTF-8, with the path of the
    // file and, when one field is wrong, the field:
    //
    //   station profile C:\evc\profiles\ac-7-type2.json: connectors[0].max_power_kw: 0 is not above zero
    //
    class StationProfilesError : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    // One profile file: its path and its bytes.
    //
    struct ProfileFile
    {
        std::filesystem::path path;
        std::string content;
    };

    // Reads one profile from the bytes of its file. The id in the file must
    // be the name of the file without ".json". Throws StationProfilesError
    // when the bytes are not UTF-8 or not JSON, when the schema version is
    // not profile_schema_version, when a field is missing or has the wrong
    // type, or when the profile breaks a rule of the domain.
    //
    domain::StationProfile parse_station_profile( const ProfileFile& file );

    // Reads every profile of the files and gives them in a fixed order: AC
    // stations first, then by the power of the station, then by id; the
    // page lists them in that order. Throws StationProfilesError for the
    // first file that is wrong, and when two files have the same id.
    //
    std::vector<domain::StationProfile> parse_station_profiles( const std::vector<ProfileFile>& files );

    // Reads the profiles of every file "*.json" in the folder, not in its
    // subfolders; other files are left alone. The folder may have letters
    // of any language in its path. Throws StationProfilesError when the
    // folder cannot be read or holds no profile, and as
    // parse_station_profiles does.
    //
    std::vector<domain::StationProfile> read_station_profiles( const std::filesystem::path& folder );

    // The profile as the text of a profile file, compact JSON in UTF-8
    // with the schema version profile_schema_version:
    //
    //   {"schema_version":1,"id":"ac-22-type2","title":"AC 22 kW",...}
    //
    // The service gives it to the program of a station, which reads it
    // like a file; parse_station_profile reads the same profile back.
    //
    std::string station_profile_text( const domain::StationProfile& profile );
}  // namespace ev_charging::infrastructure
