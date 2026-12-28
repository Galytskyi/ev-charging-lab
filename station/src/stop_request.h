#pragma once

// Tells the station when a person or the system asks it to stop, so it can
// close its connection and exit with code 0:
//
//   Windows  Ctrl+C, Ctrl+Break, the closing of the console window, a
//            log-off or a shutdown
//   Linux    SIGINT (Ctrl+C) and SIGTERM (the signal of "kill" and of a
//            container tool that stops a container)
//
// The handler only sets a flag; the station looks at it between its steps,
// at least every few tenths of a second.
//

#include <chrono>

namespace ev_charging::station
{
    class StopRequest
    {
    public:
        // Starts to catch the stop requests. Make one object, at the start
        // of the program.
        //
        StopRequest();

        // Gives the stop requests back to the handlers of the system.
        //
        ~StopRequest();

        StopRequest( const StopRequest& ) = delete;
        StopRequest& operator=( const StopRequest& ) = delete;

        // True when a stop was asked for.
        //
        bool requested() const;

        // Waits for the time given, or less when a stop is asked for in
        // the meantime. Gives true when a stop was asked for.
        //
        bool wait( std::chrono::milliseconds time ) const;
    };
}  // namespace ev_charging::station
