#pragma once

#include <string_view>

namespace ev_charging::domain
{
    // The version of the product, "MAJOR.MINOR.PATCH", for example "0.1.0".
    // The number is written only in project() of the root CMakeLists.txt;
    // the build passes it to the code, so the service, its answers and its
    // logs always show the version it was built with.
    //
    std::string_view product_version();
}  // namespace ev_charging::domain
