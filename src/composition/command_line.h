#pragma once

// The command line of ev-charging-service: what each argument asks for,
// the text of --help and the exit codes every command returns.
//
//   ev-charging-service                  reads the settings and starts the service
//   ev-charging-service --check-config   reads the settings, prints them and exits
//   ev-charging-service --version        prints the name and the version and exits
//   ev-charging-service --help           prints how to use the program and exits
//
// The program takes one argument at most. An argument it does not know is
// an error, and the message tells to run --help.
//

#include <stdexcept>
#include <string>
#include <vector>

namespace ev_charging::composition
{
    // The exit codes of the program, the same for every command; scripts
    // rely on them.
    //
    constexpr int exit_success = 0;         // All went well; with --check-config, the settings were read
    constexpr int exit_runtime_error = 1;   // The service failed while running, for example the port is taken
    constexpr int exit_settings_error = 2;  // A setting or an argument is wrong; nothing was started

    // What the command line asks the program to do.
    //
    enum class Command
    {
        run,           // No argument: start the service
        check_config,  // --check-config: read the settings, print them and exit
        version,       // --version: print the name and the version and exit
        help           // --help: print how to use the program and exit
    };

    // A command line the program does not take. what() is the message for a
    // person, in UTF-8: what is wrong and a hint to run --help.
    //
    class CommandLineError : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    // Finds the command in the arguments of the program, in UTF-8; the first
    // one is the program itself. Throws CommandLineError for an argument the
    // program does not know and for more than one argument.
    //
    Command parse_command_line( const std::vector<std::string>& arguments );

    // The text --help prints: how to start the program, its arguments, the
    // settings it reads and its exit codes. It ends with a line break.
    //
    std::string help_text();
}  // namespace ev_charging::composition
