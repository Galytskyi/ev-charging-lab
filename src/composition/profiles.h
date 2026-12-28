#pragma once

// The station profiles of the service: the files in the folder profiles
// next to the program, where the build copies them from station/profiles
// of the repository. They are read once, before the service starts, like
// the settings: a broken profile stops the program with code 2 and a
// message that names the file.
//

#include "domain/station_profile.h"

#include <filesystem>
#include <string>
#include <vector>

namespace ev_charging::composition
{
    // The name of the folder of the profile files, next to the program.
    //
    constexpr const char* profile_folder_name = "profiles";

    // The profiles the service knows, and the folder they came from.
    //
    struct StationProfiles
    {
        std::filesystem::path folder;
        std::vector<domain::StationProfile> profiles;  // AC first, then by the power of the station, then by id
    };

    // Reads every profile of the folder profiles next to the program.
    // Throws infrastructure::StationProfilesError, with the file and the
    // field in the message, when the folder or a file is wrong or when the
    // folder of the program is not known.
    //
    StationProfiles read_station_profiles_of_program();

    // The profiles as --check-config prints them, one line that ends with a
    // line break:
    //
    //   station profiles in <folder>: ac-7-type2, ac-22-type2, dc-50-multi
    //
    std::string describe_station_profiles( const StationProfiles& profiles );
}  // namespace ev_charging::composition
