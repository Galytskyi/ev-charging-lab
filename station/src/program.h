#pragma once

// The command line of ev-charging-station and what each command does:
//
//   ev-charging-station             reads the settings and runs the station until
//                              Ctrl+C, Ctrl+Break, the closing of its console,
//                              SIGTERM, or the service that closes its
//                              connection with code 1000: code 0
//   ev-charging-station --version   prints "ev-charging-station 0.1.0", code 0
//   ev-charging-station --help      prints how to use the program, code 0
//
// A wrong setting or argument writes an ERROR line to the output that says
// what is wrong, and the program exits with code 2 before it connects.
//

#include <string>
#include <string_view>
#include <vector>

namespace ev_charging::station
{
    // The name of the program, as --version and the log write it.
    //
    constexpr std::string_view program_name = "ev-charging-station";

    // The exit codes of the program; the service and scripts rely on them.
    //
    constexpr int exit_success = 0;         // The station ran and was asked to stop, or a command was done
    constexpr int exit_settings_error = 2;  // A setting or an argument is wrong; nothing was started

    // "ev-charging-station 0.1.0": the name and the version of the product.
    //
    std::string version_text();

    // Does what the command line asks and returns the exit code. The
    // arguments are UTF-8; the first one is the program itself.
    //
    int run_program( const std::vector<std::string>& arguments );
}  // namespace ev_charging::station
