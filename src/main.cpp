// The entry point of ev-charging-service. It reads the command line, does
// what it asks and returns the exit code; the service itself is built by
// the composition module.
//
//   ev-charging-service                  reads the settings and runs the
//                                        service until Ctrl+C: code 0, or
//                                        1 when the port is taken
//   ev-charging-service --check-config   reads the settings, the station
//                                        profiles and the MCP tools, prints
//                                        them, code 0
//   ev-charging-service --version        prints "ev-charging-service 0.1.0",
//                                        code 0
//   ev-charging-service --help           prints how to use the program,
//                                        code 0
//
// A wrong setting or argument, a broken station profile or a broken
// description of an MCP tool writes an ERROR line to the log that says
// what is wrong, and the program exits with code 2 before it starts
// anything. The profiles are the files of the folder profiles next to the
// program, the tools those of the folder mcp.
//
// Every command first writes the first line of the log: the time, the
// version and the folder the program runs from.
//
// Inside the service text is UTF-8. On Windows the command line comes as
// UTF-16 through wmain, because the narrow main receives it in the local
// code page and loses letters; it is converted to UTF-8 before anything
// reads it. The console is switched to UTF-8 for as long as the program
// runs, so it shows every letter, and gets its own code page back at the
// end. On Linux the command line and the terminal are UTF-8 already.
//

#include "composition/command_line.h"
#include "composition/mcp_tools.h"
#include "composition/profiles.h"
#include "composition/service.h"
#include "composition/settings.h"
#include "composition/version_text.h"
#include "infrastructure/paths.h"
#include "infrastructure/station_profiles.h"
#include "text/console.h"
#include "text/log.h"
#include "text/text_windows.h"

#include <iostream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace
{
    // Writes the first line of the log: the version of the service and the
    // folder of its program, so a log read later tells which build wrote it
    // and from where.
    //
    void log_start()
    {
        std::string folder;
        try
        {
            folder = ev_charging::infrastructure::path_to_utf8( ev_charging::infrastructure::program_folder() );
        }
        catch ( const std::system_error& )
        {
            folder = "an unknown folder";
        }

        ev_charging::text::write_log(
            ev_charging::text::LogLevel::info, ev_charging::composition::version_text() + " runs from " + folder );
    }

    // Writes a message about a wrong setting or argument to the log and
    // gives the exit code for it.
    //
    int refuse( const std::string& message )
    {
        ev_charging::text::write_log( ev_charging::text::LogLevel::error, message );
        return ev_charging::composition::exit_settings_error;
    }

    // Does what the command line asks and returns the exit code. The
    // arguments are UTF-8; the first one is the program itself.
    //
    int run( const std::vector<std::string>& arguments )
    {
        using ev_charging::composition::Command;

        Command command = Command::run;
        try
        {
            command = ev_charging::composition::parse_command_line( arguments );
        }
        catch ( const ev_charging::composition::CommandLineError& error )
        {
            return refuse( error.what() );
        }

        if ( command == Command::version )
        {
            std::cout << ev_charging::composition::version_text() << '\n';
            return ev_charging::composition::exit_success;
        }

        if ( command == Command::help )
        {
            std::cout << ev_charging::composition::help_text();
            return ev_charging::composition::exit_success;
        }

        ev_charging::composition::Settings settings;
        try
        {
            settings = ev_charging::composition::read_settings_from_environment();
        }
        catch ( const ev_charging::composition::SettingsError& error )
        {
            return refuse( error.what() );
        }

        ev_charging::composition::StationProfiles profiles;
        try
        {
            profiles = ev_charging::composition::read_station_profiles_of_program();
        }
        catch ( const ev_charging::infrastructure::StationProfilesError& error )
        {
            return refuse( error.what() );
        }

        ev_charging::composition::McpTools tools;
        try
        {
            tools = ev_charging::composition::read_mcp_tools_of_program();
        }
        catch ( const ev_charging::http::McpToolError& error )
        {
            return refuse( error.what() );
        }

        if ( command == Command::check_config )
        {
            std::cout << ev_charging::composition::describe_settings( settings )
                      << ev_charging::composition::describe_station_profiles( profiles )
                      << ev_charging::composition::describe_mcp_tools( tools );
            return ev_charging::composition::exit_success;
        }

        return ev_charging::composition::run_service( settings, profiles.profiles, tools.tools );
    }
}  // namespace

#ifdef _WIN32
int wmain( const int argc, wchar_t* argv[] )
{
    const ev_charging::text::Utf8Console console;
    log_start();

    // An argument that is not valid UTF-16 cannot become UTF-8 text; it is
    // refused like any other wrong argument.
    std::vector<std::string> arguments;
    try
    {
        arguments = ev_charging::text::arguments_to_utf8( argc, argv );
    }
    catch ( const std::range_error& )
    {
        return refuse( "an argument is not valid text" );
    }

    return run( arguments );
}
#else
int main( const int argc, char* argv[] )
{
    const ev_charging::text::Utf8Console console;
    log_start();

    return run( std::vector<std::string>( argv, argv + argc ) );
}
#endif
