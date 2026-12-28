#pragma once

#include <string>
#include <string_view>

namespace ev_charging::composition
{
    // The name of the program, as people type it and as it is printed.
    //
    constexpr std::string_view program_name = "ev-charging-service";

    // The line that --version prints: the name of the program, a space and
    // the version of the product, for example "ev-charging-service 0.1.0".
    //
    std::string version_text();
}  // namespace ev_charging::composition
