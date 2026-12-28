// Tests the one function the service runs other programs with: the
// arguments reach the program as they were given, each as one value, the
// program gets the environment it is given and nothing else, its output
// goes to its file, and a program that is not there, or a value that
// cannot be passed, is a CommandError.
//
// The program the tests run is cmake, which the build has anyway:
//
//   cmake -E echo <words>      prints the words, separated by spaces
//   cmake -E environment       prints its environment, one variable a line
//   cmake -E false             ends with exit code 1
//   cmake -E sleep <seconds>   waits
//
// The quoting of the Windows command line is tested as text on every
// system, and on Windows also against CommandLineToArgvW, which splits a
// command line the way the C runtime of a program does.
//

#include "infrastructure/command.h"
#include "infrastructure/paths.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <iterator>
#include <string>
#include <system_error>
#include <vector>

#ifdef _WIN32
#include "text/text_windows.h"

// shellapi.h needs the types of windows.h, so windows.h comes first.
// clang-format off
#include <windows.h>
#include <shellapi.h>
// clang-format on
#endif

namespace
{
    using ev_charging::infrastructure::Command;
    using ev_charging::infrastructure::CommandError;
    using ev_charging::infrastructure::environment_of_service;
    using ev_charging::infrastructure::run_command;
    using ev_charging::infrastructure::start_command;
    using ev_charging::infrastructure::windows_command_line;

    // The output file of the tests, in the temporary folder of the
    // system; removed after each test.
    //
    class CommandRun : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            folder_ = std::filesystem::temp_directory_path() / "evc-command-test";
            std::filesystem::create_directories( folder_ );
            output_ = folder_ / "output.txt";
        }

        void TearDown() override
        {
            std::error_code ignored;
            std::filesystem::remove_all( folder_, ignored );
        }

        // A command of cmake -E with the environment of the test and the
        // output file of the test.
        //
        Command cmake( std::vector<std::string> arguments ) const
        {
            arguments.insert( arguments.begin(), "-E" );
            return { EVC_CMAKE_PROGRAM, arguments, environment_of_service(), output_, false, {} };
        }

        // The content of the output file, without the carriage returns of
        // Windows.
        //
        std::string output() const
        {
            std::ifstream file( output_, std::ios::binary );
            std::string content( ( std::istreambuf_iterator<char>( file ) ), std::istreambuf_iterator<char>() );
            content.erase( std::remove( content.begin(), content.end(), '\r' ), content.end() );
            return content;
        }

        std::filesystem::path folder_;
        std::filesystem::path output_;
    };

    TEST( WindowsCommandLine, LeavesPlainArgumentsAsTheyAre )
    {
        EXPECT_EQ(
            windows_command_line( "podman", { "run", "-d", "--name", "evc-st-7f3a" } ),
            "\"podman\" run -d --name evc-st-7f3a" );
    }

    TEST( WindowsCommandLine, QuotesAnEmptyArgumentAndOneWithSpaces )
    {
        EXPECT_EQ(
            windows_command_line( "C:\\Program Files\\a.exe", { "", "two words" } ),
            "\"C:\\Program Files\\a.exe\" \"\" \"two words\"" );
    }

    TEST( WindowsCommandLine, EscapesQuotesAndTheBackslashesBeforeThem )
    {
        EXPECT_EQ( windows_command_line( "a", { "say \"hi\"" } ), "\"a\" \"say \\\"hi\\\"\"" );
        EXPECT_EQ( windows_command_line( "a", { "x\\\"y" } ), "\"a\" \"x\\\\\\\"y\"" );
        EXPECT_EQ( windows_command_line( "a", { "C:\\folder with space\\" } ), "\"a\" \"C:\\folder with space\\\\\"" );
        EXPECT_EQ( windows_command_line( "a", { "C:\\folder\\" } ), "\"a\" C:\\folder\\" );
    }

    TEST( WindowsCommandLine, RefusesAProgramWithAQuote )
    {
        EXPECT_THROW( windows_command_line( "a\"b", {} ), CommandError );
    }

#ifdef _WIN32
    // Arguments that a careless command line breaks: empty, with spaces,
    // with quotes, with backslashes before a quote and at the end, with a
    // tab, with letters of several languages, and one that looks like an
    // option of a shell.
    //
    const std::vector<std::string> tricky_arguments = {
        "",
        "two words",
        "say \"hi\"",
        "C:\\folder\\",
        "C:\\folder with space\\",
        "back\\\\\"slash",
        "tab\there",
        "Київ Подъезд Crème 🔌",
        "a; rm -rf / & echo $HOME | more",
    };

    TEST( WindowsCommandLine, IsSplitBackIntoTheSameArguments )
    {
        const std::wstring line = ev_charging::text::utf8_to_utf16( windows_command_line( "a.exe", tricky_arguments ) );
        int count = 0;
        wchar_t** const split = CommandLineToArgvW( line.c_str(), &count );
        ASSERT_NE( split, nullptr );

        std::vector<std::string> arguments;
        for ( int index = 1; index < count; ++index )
        {
            arguments.push_back( ev_charging::text::utf16_to_utf8( split[index] ) );
        }
        LocalFree( split );

        EXPECT_EQ( arguments, tricky_arguments );
    }
#endif

    TEST_F( CommandRun, PassesTheArgumentsAndWritesTheOutputToItsFile )
    {
        EXPECT_EQ( run_command( cmake( { "echo", "one", "two words" } ) ), 0 );
        EXPECT_EQ( output(), "one two words\n" );
    }

    TEST_F( CommandRun, AddsToTheOutputFileWhenAsked )
    {
        Command command = cmake( { "echo", "line" } );
        command.append_output = true;
        ASSERT_EQ( run_command( command ), 0 );
        ASSERT_EQ( run_command( command ), 0 );

        EXPECT_EQ( output(), "line\nline\n" );
    }

    TEST_F( CommandRun, GivesTheExitCodeOfTheProgram )
    {
        EXPECT_EQ( run_command( cmake( { "false" } ) ), 1 );
    }

    TEST_F( CommandRun, GivesTheProgramOnlyTheEnvironmentOfTheCommand )
    {
        Command command = cmake( { "environment" } );
        command.environment = { { "EVC_COMMAND_TEST", "given" } };
#ifdef _WIN32
        // Windows needs SystemRoot to start most programs.
        command.environment.emplace_back( "SystemRoot", "C:\\Windows" );
        for ( const auto& variable : environment_of_service() )
        {
            if ( variable.first == "SystemRoot" )
            {
                command.environment.back() = variable;
            }
        }
#endif
        ASSERT_EQ( run_command( command ), 0 );

        const std::string text = output();
        EXPECT_NE( text.find( "EVC_COMMAND_TEST=given\n" ), std::string::npos ) << text;
        EXPECT_EQ( text.find( "PATH=" ), std::string::npos ) << text;
    }

    TEST_F( CommandRun, WaitsForAndEndsAProgramThatRuns )
    {
        ev_charging::infrastructure::ChildProcess process = start_command( cmake( { "sleep", "30" } ) );
        EXPECT_NE( process.id(), 0u );
        EXPECT_FALSE( process.wait_for( std::chrono::milliseconds( 100 ) ) );

        process.terminate();
        EXPECT_NE( process.wait(), 0 );
    }

    TEST_F( CommandRun, RefusesAProgramThatIsNotThere )
    {
        Command command = cmake( { "echo" } );
        command.program = ev_charging::infrastructure::path_to_utf8( folder_ / "missing-program" );
        EXPECT_THROW( start_command( command ), CommandError );
    }

    TEST_F( CommandRun, RefusesANullCharacterInAnArgumentOrAVariable )
    {
        EXPECT_THROW( start_command( cmake( { std::string( "a\0b", 3 ) } ) ), CommandError );

        Command command = cmake( { "echo" } );
        command.environment.emplace_back( "EVC_A=B", "c" );
        EXPECT_THROW( start_command( command ), CommandError );
    }

    TEST( EnvironmentOfService, HoldsThePathOfTheSearch )
    {
        const auto variables = environment_of_service();
        const bool found = std::any_of(
            variables.begin(),
            variables.end(),
            []( const auto& variable )
            {
                std::string name = variable.first;
                std::transform(
                    name.begin(),
                    name.end(),
                    name.begin(),
                    []( const unsigned char character )
                    {
                        return static_cast<char>( std::toupper( character ) );
                    } );
                return name == "PATH";
            } );

        EXPECT_TRUE( found );
    }
}  // namespace
