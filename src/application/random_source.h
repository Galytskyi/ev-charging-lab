#pragma once

// The source of random bytes, as a port: application takes the ids and
// the tokens of new stations from it; infrastructure gives the generator
// of the system, which is fit for secrets, and a test gives bytes it
// chooses, so the ids of its stations are known in advance.
//

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ev_charging::application
{
    // Gives random bytes. It may be called from several threads at once.
    //
    class IRandomSource
    {
    public:
        virtual ~IRandomSource() = default;

        // Gives count random bytes. Throws std::runtime_error when the
        // source cannot give them.
        //
        virtual std::vector<std::uint8_t> bytes( std::size_t count ) = 0;
    };
}  // namespace ev_charging::application
