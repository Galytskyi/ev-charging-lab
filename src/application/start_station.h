#pragma once

// The use case "start a station": an administrator asks for a new station
// with a name, a profile and a place on the map, and the service starts
// its program.
//
//   start( "station-01", "ac-22-type2", { 50.4501, 30.5234, "Kyiv" } )
//      |  the name: 1 to 32 Latin letters, digits and "-"?
//      |  the place: latitude, longitude and address keep their rules?
//      |  the profile: known? speaks a protocol of the service?
//      |  a new id "st-7f3a" not used by another station, and a token of
//      |  32 random bytes
//      v
//   StationList::add   "starting"; the name must be free and the list
//      |               must have a free place
//      |
//      v
//   IStationRuntime::start   the program starts; nobody waits for it
//      |
//      +-- it failed: the station leaves the list again
//      |
//      +-- a stop of the station came meanwhile: the program is handed to
//          the stop of a program alone, which ends it on another thread
//
// The stop of a station may ask the runtime before the program is there,
// find nothing to end, and take the station out of the list; so a station
// that is "stopping", or gone, once its program has started has its
// program ended again. A second stop of a program that has ended is
// harmless, and the request does not wait for it.
//
// The station tells itself, over its connection, that it is alive; until
// then it stays "starting", and the list makes it "failed" when it does
// not boot in time.
//

#include "application/random_source.h"
#include "application/station_list.h"
#include "application/station_runtime.h"
#include "domain/station_location.h"
#include "domain/station_profile.h"

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ev_charging::application
{
    // The longest name of a station, in characters.
    //
    constexpr std::size_t longest_station_name = 32;

    // The profile of a new station when the request names none.
    //
    constexpr std::string_view default_profile_id = "ac-22-type2";

    // How many random bytes the token of a station has; as text it is
    // twice as many hexadecimal digits.
    //
    constexpr std::size_t station_token_bytes = 32;

    // The protocol the service speaks with its stations. A profile of
    // another protocol is listed, but its station is not started.
    //
    constexpr domain::Protocol supported_protocol = domain::Protocol::ocpp_1_6;

    // True when the name may be the name of a station: 1 to 32 characters,
    // each a Latin letter, a digit or "-". The name becomes the name of a
    // container or of a log file, so it is ASCII on purpose.
    //
    bool is_valid_station_name( std::string_view name );

    // What came of a request to start a station.
    //
    enum class StartResult
    {
        started,                 // The program is started; the station is "starting"
        invalid_name,            // The name breaks its rule
        invalid_location,        // The place breaks a rule; StartOutcome::location_problem says which
        profile_not_found,       // No profile has the id
        protocol_not_supported,  // The profile speaks a protocol the service does not speak yet
        name_taken,              // Another station has the name
        limit_reached,           // The list holds its most stations already
        runtime_unavailable      // The program could not be started; the station left the list
    };

    // Ends the program of the station with the id, which has no station to
    // run for any more, and returns at once: StationStopper::stop_program
    // in the service.
    //
    using ProgramStop = std::function<void( const std::string& station_id )>;

    // The outcome of a request to start a station.
    //
    struct StartOutcome
    {
        StartResult result = StartResult::started;
        std::optional<Station>
            station;  // When started: the new station, as it was put in the list, even when a stop came since
        std::string runtime_failure;  // When the runtime failed: what it said, for the log alone

        // When the place is invalid: the first rule it breaks.
        domain::LocationProblem location_problem = domain::LocationProblem::none;
    };

    // Starts stations: checks the request, puts the station in the list
    // and asks the runtime to start its program. It may be called from
    // several threads at once.
    //
    class StationStarter
    {
    public:
        // Makes the use case with the list of stations, the profiles the
        // service knows, the runtime of the stations, the source of random
        // bytes and the stop of a program alone, which must not be empty.
        // The list, the runtime, the source and what the stop uses must
        // outlive it.
        //
        StationStarter(
            StationList& stations,
            std::vector<domain::StationProfile> profiles,
            IStationRuntime& runtime,
            IRandomSource& random,
            ProgramStop stop_program );

        // Starts a station with the name, the profile and the place, as the
        // diagram above shows; the checks are made in that order, and the
        // first one that fails gives the result. Throws std::runtime_error
        // when the source of random bytes fails.
        //
        StartOutcome
        start( const std::string& name, std::string_view profile_id, const domain::StationLocation& location );

    private:
        // The profile with the id, or null.
        //
        const domain::StationProfile* profile_of( std::string_view id ) const;

        // A station id made of random bytes: "st-" and 4 hexadecimal
        // digits.
        //
        std::string random_station_id();

        StationList& stations_;
        std::vector<domain::StationProfile> profiles_;
        IStationRuntime& runtime_;
        IRandomSource& random_;
        ProgramStop stop_program_;
    };
}  // namespace ev_charging::application
