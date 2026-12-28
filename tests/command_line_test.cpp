// Tests that the command line of ev-charging-service is read as it should:
// no argument starts the service, each known flag gives its command, and an
// unknown argument or more than one argument is an error whose message
// names the mistake and tells to run --help.
//

#include "composition/command_line.h"

#include <gtest/gtest.h>
#include <string>
#include <vector>

namespace
{
    using ev_charging::composition::Command;
    using ev_charging::composition::CommandLineError;
    using ev_charging::composition::parse_command_line;

    // The message of the error this command line gives, or a note that there
    // was no error. The program itself comes first, as on a real command
    // line.
    //
    std::string command_line_error( const std::vector<std::string>& arguments )
    {
        std::vector<std::string> command_line = { "ev-charging-service" };
        command_line.insert( command_line.end(), arguments.begin(), arguments.end() );

        try
        {
            parse_command_line( command_line );
        }
        catch ( const CommandLineError& error )
        {
            return error.what();
        }

        return "no error";
    }

    // Without an argument the service starts.
    //
    TEST( CommandLine, StartsTheServiceWithoutAnArgument )
    {
        EXPECT_EQ( parse_command_line( { "ev-charging-service" } ), Command::run );
    }

    // Each known flag gives its command.
    //
    TEST( CommandLine, KnowsCheckConfigVersionAndHelp )
    {
        EXPECT_EQ( parse_command_line( { "ev-charging-service", "--check-config" } ), Command::check_config );
        EXPECT_EQ( parse_command_line( { "ev-charging-service", "--version" } ), Command::version );
        EXPECT_EQ( parse_command_line( { "ev-charging-service", "--help" } ), Command::help );
    }

    // An unknown argument is named in the message, with the hint to run
    // --help; letters outside ASCII stay as they were typed.
    //
    TEST( CommandLine, RefusesAnUnknownArgumentWithAHint )
    {
        EXPECT_EQ(
            command_line_error( { "--unknown" } ),
            R"(unknown argument "--unknown"; run ev-charging-service --help to see the arguments)" );
        EXPECT_EQ(
            command_line_error( { "--перевірка" } ),
            R"(unknown argument "--перевірка"; run ev-charging-service --help to see the arguments)" );
    }

    // A flag is matched exactly: another case or a missing dash is unknown.
    //
    TEST( CommandLine, MatchesAFlagExactly )
    {
        EXPECT_NE( command_line_error( { "--Check-Config" } ), "no error" );
        EXPECT_NE( command_line_error( { "-check-config" } ), "no error" );
        EXPECT_NE( command_line_error( { "" } ), "no error" );
    }

    // Two known flags at once are refused; an unknown one among them is
    // named first.
    //
    TEST( CommandLine, TakesOneArgumentAtATime )
    {
        EXPECT_EQ(
            command_line_error( { "--check-config", "--version" } ),
            "the program takes one argument at a time; run ev-charging-service --help to see the arguments" );
        EXPECT_EQ(
            command_line_error( { "--version", "--nope" } ),
            R"(unknown argument "--nope"; run ev-charging-service --help to see the arguments)" );
    }

    // --help names every flag, the settings, the folder of the station
    // profiles and the exit codes.
    //
    TEST( CommandLine, HelpNamesTheFlagsTheSettingsAndTheExitCodes )
    {
        const std::string help = ev_charging::composition::help_text();

        EXPECT_NE( help.find( "--check-config" ), std::string::npos );
        EXPECT_NE( help.find( "--version" ), std::string::npos );
        EXPECT_NE( help.find( "--help" ), std::string::npos );
        EXPECT_NE( help.find( "EVC_PORT" ), std::string::npos );
        EXPECT_NE( help.find( "EVC_ADMIN_TOKEN" ), std::string::npos );
        EXPECT_NE( help.find( "EVC_STATION_RUNTIME" ), std::string::npos );
        EXPECT_NE( help.find( "EVC_STATION_EXECUTABLE" ), std::string::npos );
        EXPECT_NE( help.find( "EVC_CONTAINER_COMMAND" ), std::string::npos );
        EXPECT_NE( help.find( "EVC_STATION_IMAGE" ), std::string::npos );
        EXPECT_NE( help.find( "profiles" ), std::string::npos );
        EXPECT_NE( help.find( "Exit codes" ), std::string::npos );
    }
}  // namespace
