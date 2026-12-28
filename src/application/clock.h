#pragma once

// The clock of the service, as a port: application asks it for the
// current time, infrastructure gives the clock of the system, and a test
// gives a clock of its own that it moves by hand, so a timeout of 30 s is
// tested without waiting 30 s.
//

#include <chrono>

namespace ev_charging::application
{
    // A moment in time, in UTC: the time points of the clock of the
    // system, which count from 1970-01-01T00:00:00Z.
    //
    using TimePoint = std::chrono::system_clock::time_point;

    // Tells the current time. It may be called from several threads at
    // once.
    //
    class IClock
    {
    public:
        virtual ~IClock() = default;

        // The current time.
        //
        virtual TimePoint now() const = 0;
    };
}  // namespace ev_charging::application
