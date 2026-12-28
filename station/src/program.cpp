// Reads the command line and the settings of the station and runs it. Every
// line of the output is a line of the log: the time in UTC, the level and
// the message, in UTF-8.
//

#include "program.h"

#include "domain/version.h"
#include "station_client.h"
#include "station_settings.h"
#include "stop_request.h"
#include "text/log.h"

#include <iostream>

#ifndef _WIN32
#include <csignal>
#endif

namespace ev_charging::station
{
    namespace
    {
        // The arguments the program knows, as people type them.
        //
        constexpr std::string_view version_flag = "--version";
        constexpr std::string_view help_flag = "--help";

        // The text --help prints. It ends with a line break.
        //
        std::string help_text()
        {
            std::string text = "Usage: " + std::string( program_name ) + " [--version | --help]\n\n";
            text += "Runs one simulated charging station: it connects to the service over\n";
            text += "WebSocket, speaks OCPP 1.6J and reports that it is alive.\n\n";
            text += "Settings, all required, from environment variables:\n";
            text += "  " + std::string( station_id_variable ) + "       the id the service gave the station\n";
            text += "  " + std::string( service_url_variable ) + "      ws://<host>:<port>/stations/<id>/connection\n";
            text += "  " + std::string( station_token_variable ) + "    the token of the station\n";
            text += "  " + std::string( station_profile_variable ) + "  the profile of the station as JSON\n\n";
            text += "Exit codes:\n";
            text += "  " + std::to_string( exit_success ) +
                    "  stopped by Ctrl+C, Ctrl+Break, the closing of the console or SIGTERM,\n"
                    "     or by the service, which closed the connection with code 1000\n";
            text += "  " + std::to_string( exit_settings_error ) +
                    "  a setting or an argument is wrong; nothing was started\n";

            return text;
        }

        // Keeps a broken connection from ending the program. On Linux a
        // write to a connection the other side has closed raises SIGPIPE,
        // which ends the process unless it is ignored, and the HTTP library
        // ignores it only in its server, not in the client the station
        // uses. Ignored, the write fails instead, the station sees the
        // connection lost and connects again. Windows has no such signal.
        //
        void ignore_broken_connections()
        {
#ifndef _WIN32
            std::signal( SIGPIPE, SIG_IGN );
#endif
        }

        // Writes a message about a wrong setting or argument to the output
        // and gives the exit code for it.
        //
        int refuse( const std::string& message )
        {
            text::write_log( text::LogLevel::error, message );
            return exit_settings_error;
        }
    }  // namespace

    std::string version_text()
    {
        return std::string( program_name ) + " " + std::string( domain::product_version() );
    }

    int run_program( const std::vector<std::string>& arguments )
    {
        const std::string hint =
            "; run " + std::string( program_name ) + " " + std::string( help_flag ) + " to see the arguments";
        if ( arguments.size() > 2 )
        {
            return refuse( "the program takes one argument at a time" + hint );
        }
        if ( arguments.size() == 2 )
        {
            if ( arguments[1] == version_flag )
            {
                std::cout << version_text() << '\n';
                return exit_success;
            }
            if ( arguments[1] == help_flag )
            {
                std::cout << help_text();
                return exit_success;
            }

            return refuse( "unknown argument \"" + arguments[1] + "\"" + hint );
        }

        StationSettings settings;
        try
        {
            settings = read_station_settings_from_environment();
        }
        catch ( const SettingsError& error )
        {
            return refuse( error.what() );
        }

        text::write_log(
            text::LogLevel::info,
            version_text() + " runs as station " + settings.station_id + " with the profile " + settings.profile.id );

        ignore_broken_connections();
        const StopRequest stop;
        const int exit_code = run_station( settings, stop );
        if ( exit_code == exit_success )
        {
            text::write_log( text::LogLevel::info, "stopped" );
        }

        return exit_code;
    }
}  // namespace ev_charging::station
