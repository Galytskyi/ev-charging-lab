#pragma once

// The generator of random bytes of the system behind the random source
// port of application: BCryptGenRandom on Windows, getrandom on Linux.
// Both are fit for secrets such as the tokens of the stations.
//

#include "application/random_source.h"

namespace ev_charging::infrastructure
{
    // The random bytes of the system. It keeps no state, so one object
    // serves every thread.
    //
    class SystemRandom final : public application::IRandomSource
    {
    public:
        // Gives count random bytes of the system. Throws
        // std::runtime_error when the system does not give them.
        //
        std::vector<std::uint8_t> bytes( std::size_t count ) override;
    };
}  // namespace ev_charging::infrastructure
