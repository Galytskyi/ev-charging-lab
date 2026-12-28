#pragma once

// The clock of the system behind the clock port of application: the time
// the service runs on.
//

#include "application/clock.h"

namespace ev_charging::infrastructure
{
    // The clock of the system. It keeps no state, so one object serves
    // every thread.
    //
    class SystemClock final : public application::IClock
    {
    public:
        application::TimePoint now() const override;
    };
}  // namespace ev_charging::infrastructure
