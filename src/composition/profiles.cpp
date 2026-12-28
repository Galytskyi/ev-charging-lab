#include "composition/profiles.h"

#include "infrastructure/paths.h"
#include "infrastructure/station_profiles.h"

#include <system_error>

namespace ev_charging::composition
{
    StationProfiles read_station_profiles_of_program()
    {
        StationProfiles result;
        try
        {
            result.folder = infrastructure::program_folder() / profile_folder_name;
        }
        catch ( const std::system_error& error )
        {
            throw infrastructure::StationProfilesError(
                std::string( "the folder of station profiles cannot be found: " ) + error.what() );
        }

        result.profiles = infrastructure::read_station_profiles( result.folder );

        return result;
    }

    std::string describe_station_profiles( const StationProfiles& profiles )
    {
        std::string text = "station profiles in " + infrastructure::path_to_utf8( profiles.folder ) + ":";
        for ( std::size_t place = 0; place < profiles.profiles.size(); ++place )
        {
            text += place == 0 ? " " : ", ";
            text += profiles.profiles[place].id;
        }
        text += '\n';

        return text;
    }
}  // namespace ev_charging::composition
