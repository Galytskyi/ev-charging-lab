#include "domain/version.h"

// The build defines EVC_PRODUCT_VERSION from project() of the root
// CMakeLists.txt. Without it the service would not know its version, so the
// build stops here instead of guessing a number.
//
#ifndef EVC_PRODUCT_VERSION
#error "EVC_PRODUCT_VERSION is not defined: build the service with its CMake project."
#endif

namespace ev_charging::domain
{
    std::string_view product_version()
    {
        return EVC_PRODUCT_VERSION;
    }
}  // namespace ev_charging::domain
