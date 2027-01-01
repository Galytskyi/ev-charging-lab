#pragma once

// The station runtime, as a port: what starts and stops the program of a
// station, ev-charging-station. application asks it to start a station and
// does not wait for the station; infrastructure gives a runtime that runs
// each station as a process on Windows or as a container on Linux, and a
// test gives one of its own that starts nothing.
//
//   start( station )   the program gets the id, the token and the profile
//                      of the station, connects to the service and boots
//   stop( station id ) the program of the station ends: by itself within
//                      10 s, or by force after them
//
// Whether a started station is alive is not asked here: the station tells
// it itself over its connection to the service.
//

#include "domain/station_profile.h"

#include <chrono>
#include <stdexcept>
#include <string>
#include <string_view>

namespace ev_charging::application
{
    // How long the program of a station has to end by itself once it is
    // asked to end, before its runtime ends it by force. The program needs
    // well under a second to close its connection and exit; 10 s leaves
    // room for a slow container.
    //
    constexpr std::chrono::seconds stop_grace_period{ 10 };

    // What a runtime needs to start the program of a station.
    //
    struct StationToStart
    {
        std::string id;                  // "st-7f3a": the id the station connects with
        std::string name;                // "station-01": Latin letters, digits and "-"
        std::string token;               // The secret the station signs in with; never written to a log
        domain::StationProfile profile;  // The type of the station, which its program reads
    };

    // The program of a station could not be started or stopped. what() is
    // for the log of the service: what failed and why, never the token.
    //
    class StationRuntimeError : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    // Starts and stops the programs of the stations. It may be called from
    // several threads at once.
    //
    class IStationRuntime
    {
    public:
        virtual ~IStationRuntime() = default;

        // Starts the program of the station and returns at once, without
        // waiting for the station to connect. Throws StationRuntimeError
        // when the program cannot be started.
        //
        virtual void start( const StationToStart& station ) = 0;

        // Ends the program of the station with the id and waits until it
        // has ended: it gives the program stop_grace_period to end by
        // itself, and then ends it by force. The program is asked to end
        // before: a process by the service, which closes its connection,
        // a container by the container command. A station this runtime did
        // not start, or has stopped already, is left alone. Throws
        // StationRuntimeError when the program cannot be ended.
        //
        virtual void stop( std::string_view station_id ) = 0;
    };
}  // namespace ev_charging::application
