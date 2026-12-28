#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace ev_charging::text
{
    // Reads an environment variable of the service, for example the port
    // it listens on, and gives its value as UTF-8 text.
    //
    // The name and the value may hold any letter. On Windows both cross the
    // boundary as UTF-16, because the narrow std::getenv reads the value in
    // the local code page and loses letters; on Linux the value is taken as
    // it is.
    //
    // Gives nothing when the variable is not set. A variable set to an empty
    // value is not set on Windows, so it gives nothing there too. Throws
    // std::range_error when the name or the value is not valid text.
    //
    std::optional<std::string> environment_variable( std::string_view name );
}  // namespace ev_charging::text
