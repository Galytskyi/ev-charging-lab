#include "infrastructure/system_random.h"

#include <stdexcept>

#ifdef _WIN32
// bcrypt.h needs the types of windows.h, so windows.h comes first.
// clang-format off
#include <windows.h>
#include <bcrypt.h>
// clang-format on
#else
#include <cerrno>
#include <sys/random.h>
#endif

namespace ev_charging::infrastructure
{
    std::vector<std::uint8_t> SystemRandom::bytes( const std::size_t count )
    {
        std::vector<std::uint8_t> bytes( count );

#ifdef _WIN32
        // The generator the system prefers; no algorithm handle is opened.
        const NTSTATUS status = BCryptGenRandom(
            nullptr, bytes.data(), static_cast<ULONG>( bytes.size() ), BCRYPT_USE_SYSTEM_PREFERRED_RNG );
        if ( !BCRYPT_SUCCESS( status ) )
        {
            throw std::runtime_error( "the system gave no random bytes" );
        }
#else
        // getrandom may give fewer bytes than asked, or be stopped by a
        // signal; it is called again for the rest.
        std::size_t filled = 0;
        while ( filled < bytes.size() )
        {
            const ssize_t got = getrandom( bytes.data() + filled, bytes.size() - filled, 0 );
            if ( got < 0 && errno != EINTR )
            {
                throw std::runtime_error( "the system gave no random bytes" );
            }

            if ( got > 0 )
            {
                filled += static_cast<std::size_t>( got );
            }
        }
#endif

        return bytes;
    }
}  // namespace ev_charging::infrastructure
