// Reads the command line of ev-charging-service and builds the text of
// --help. The arguments come in UTF-8 and may hold any letter; one that is
// not known is quoted in the message as it was typed.
//

#include "composition/command_line.h"

#include "composition/mcp_tools.h"
#include "composition/profiles.h"
#include "composition/settings.h"
#include "composition/version_text.h"

#include <string>
#include <string_view>

namespace ev_charging::composition
{
    namespace
    {
        // The arguments the program knows, as people type them.
        //
        constexpr std::string_view check_config_flag = "--check-config";
        constexpr std::string_view version_flag = "--version";
        constexpr std::string_view help_flag = "--help";

        // The hint at the end of every message about the command line.
        //
        std::string help_hint()
        {
            return "; run " + std::string( program_name ) + " " + std::string( help_flag ) + " to see the arguments";
        }
    }  // namespace

    Command parse_command_line( const std::vector<std::string>& arguments )
    {
        if ( arguments.size() <= 1 )
        {
            return Command::run;
        }

        // An unknown argument is named first, wherever it stands, because
        // it is the more likely mistake.
        Command command = Command::run;
        for ( std::size_t index = 1; index < arguments.size(); ++index )
        {
            const std::string& argument = arguments[index];
            if ( argument == check_config_flag )
            {
                command = Command::check_config;
            }
            else if ( argument == version_flag )
            {
                command = Command::version;
            }
            else if ( argument == help_flag )
            {
                command = Command::help;
            }
            else
            {
                throw CommandLineError( "unknown argument \"" + argument + "\"" + help_hint() );
            }
        }

        if ( arguments.size() > 2 )
        {
            throw CommandLineError( "the program takes one argument at a time" + help_hint() );
        }

        return command;
    }

    std::string help_text()
    {
        const std::string name( program_name );
        const std::string port_name( port_variable );
        const std::string port_default = std::to_string( default_port );
        const std::string token_name( admin_token_variable );

        return "Usage: " + name +
               " [--check-config | --version | --help]\n"
               "\n"
               "Without an argument the service reads its settings, station profiles and MCP tools and starts.\n"
               "\n"
               "  --check-config  read the settings, the station profiles and the MCP tools, print them and exit;\n"
               "                  the service does not start\n"
               "  --version       print the name and the version of the service and exit\n"
               "  --help          print this text and exit\n"
               "\n"
               "Settings, from environment variables:\n"
               "  " +
               port_name + "  port of the service, a whole number from 1 to 65535; " + port_default +
               " when not set\n"
               "  " +
               token_name +
               "  the administrator token, which every request to /v1/ carries as\n"
               "                   \"Authorization: Bearer <token>\"; required\n"
               "  " +
               std::string( station_runtime_variable ) +
               "  how the stations run: process (Windows only) or container; process on Windows,\n"
               "                       container elsewhere, when not set\n"
               "  " +
               std::string( station_executable_variable ) +
               "  the path of ev-charging-station.exe; required when the stations run as\n"
               "                          processes\n"
               "  " +
               std::string( container_command_variable ) +
               "   the container command for containers, split on spaces; " + std::string( default_container_command ) +
               " when not set\n"
               "  " +
               std::string( station_image_variable ) + "       the image of the station containers; " +
               std::string( default_station_image ) +
               " when not set\n"
               "\n"
               "Station profiles: the files *.json of the folder " +
               profile_folder_name +
               " next to the program.\n"
               "MCP tools: the files *.json of the folder " +
               mcp_tool_folder_name +
               " next to the program, one description for each tool.\n"
               "\n"
               "Exit codes:\n"
               "  0  all went well; with --check-config, the settings, the station profiles and the MCP tools\n"
               "     were read\n"
               "  1  an error while running, for example the port is taken\n"
               "  2  a setting, an argument, a station profile or an MCP tool is wrong\n";
    }
}  // namespace ev_charging::composition
