#include "infrastructure/system_clock.h"

namespace ev_charging::infrastructure
{
    application::TimePoint SystemClock::now() const
    {
        return std::chrono::system_clock::now();
    }
}  // namespace ev_charging::infrastructure
