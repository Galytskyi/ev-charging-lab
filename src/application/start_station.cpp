#include "application/start_station.h"

#include "domain/station_state.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>

namespace ev_charging::application
{
    namespace
    {
        // How many random bytes a station id has: 2 bytes are the 4
        // hexadecimal digits after "st-".
        //
        constexpr std::size_t station_id_bytes = 2;

        // How many random ids are tried before the start gives up. With
        // 65 536 ids and a few hundred stations at most, one try is almost
        // always enough.
        //
        constexpr int station_id_tries = 100;

        // The bytes as hexadecimal digits in lower case, two for each
        // byte: { 0x7f, 0x3a } is "7f3a".
        //
        std::string hex_text( const std::vector<std::uint8_t>& bytes )
        {
            constexpr std::string_view digits = "0123456789abcdef";

            std::string text;
            text.reserve( bytes.size() * 2 );
            for ( const std::uint8_t byte : bytes )
            {
                text += digits[byte >> 4];
                text += digits[byte & 0x0f];
            }

            return text;
        }

        // True for the characters a station name may have.
        //
        bool is_name_character( const char character )
        {
            return ( character >= 'A' && character <= 'Z' ) || ( character >= 'a' && character <= 'z' ) ||
                   ( character >= '0' && character <= '9' ) || character == '-';
        }
    }  // namespace

    bool is_valid_station_name( const std::string_view name )
    {
        // Every character of a valid name is ASCII, so here the number of
        // bytes is the number of characters; a letter outside ASCII is
        // refused by the check of the characters.
        return !name.empty() && name.size() <= longest_station_name &&
               std::all_of( name.begin(), name.end(), is_name_character );
    }

    StationStarter::StationStarter(
        StationList& stations,
        std::vector<domain::StationProfile> profiles,
        IStationRuntime& runtime,
        IRandomSource& random,
        ProgramStop stop_program )
        : stations_( stations ), profiles_( std::move( profiles ) ), runtime_( runtime ), random_( random ),
          stop_program_( std::move( stop_program ) )
    {
    }

    StartOutcome StationStarter::start(
        const std::string& name,
        const std::string_view profile_id,
        const domain::StationLocation& location )
    {
        StartOutcome outcome;
        if ( !is_valid_station_name( name ) )
        {
            outcome.result = StartResult::invalid_name;
            return outcome;
        }

        outcome.location_problem = domain::check_location( location );
        if ( outcome.location_problem != domain::LocationProblem::none )
        {
            outcome.result = StartResult::invalid_location;
            return outcome;
        }

        const domain::StationProfile* profile = profile_of( profile_id );
        if ( profile == nullptr )
        {
            outcome.result = StartResult::profile_not_found;
            return outcome;
        }

        if ( profile->protocol != supported_protocol )
        {
            outcome.result = StartResult::protocol_not_supported;
            return outcome;
        }

        StationToStart station{ "", name, hex_text( random_.bytes( station_token_bytes ) ), *profile };

        // A random id may belong to a station already; then another one
        // is taken. The list checks the id and the name under one lock.
        AddResult added = AddResult::id_taken;
        for ( int attempt = 0; attempt < station_id_tries && added == AddResult::id_taken; ++attempt )
        {
            station.id = random_station_id();
            added = stations_.add( station.id, station.name, station.token, station.profile, location );
        }

        if ( added == AddResult::name_taken )
        {
            outcome.result = StartResult::name_taken;
            return outcome;
        }

        if ( added == AddResult::limit_reached )
        {
            outcome.result = StartResult::limit_reached;
            return outcome;
        }

        if ( added == AddResult::id_taken )
        {
            outcome.result = StartResult::runtime_unavailable;
            outcome.runtime_failure = "no free station id was found";
            return outcome;
        }

        // The station is taken from the list before its program starts, so
        // the answer shows it "starting" even when the program is quick to
        // boot.
        outcome.station = stations_.find( station.id );
        try
        {
            runtime_.start( station );
        }
        catch ( const StationRuntimeError& error )
        {
            stations_.remove( station.id );
            outcome.result = StartResult::runtime_unavailable;
            outcome.station.reset();
            outcome.runtime_failure = error.what();
            return outcome;
        }

        // A stop that came while the program was starting may have found no
        // program to end, and may take the station out of the list, or
        // has done it already; the program that started after it is
        // ended on the thread of the stops, so this request does not wait.
        const std::optional<Station> now = stations_.find( station.id );
        if ( !now || now->state == domain::StationState::stopping )
        {
            stop_program_( station.id );
        }

        outcome.result = StartResult::started;

        return outcome;
    }

    const domain::StationProfile* StationStarter::profile_of( const std::string_view id ) const
    {
        const auto profile = std::find_if(
            profiles_.begin(),
            profiles_.end(),
            [id]( const domain::StationProfile& candidate )
            {
                return candidate.id == id;
            } );

        return profile == profiles_.end() ? nullptr : &*profile;
    }

    std::string StationStarter::random_station_id()
    {
        return "st-" + hex_text( random_.bytes( station_id_bytes ) );
    }
}  // namespace ev_charging::application
