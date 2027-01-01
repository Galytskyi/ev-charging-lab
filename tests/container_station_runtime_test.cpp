// Tests the container runtime against a fake container command, a small
// test program that writes down each call instead of starting a container
// (tests/fake_container_command.cpp). So the exact list of arguments is
// seen on any system, without podman or docker:
//
//   test --> ContainerStationRuntime( { fake, record file }, image, ... )
//                 |  start, stop
//                 v
//            fake-container-command <record file> network inspect ...
//            fake-container-command <record file> run -d ... <image>
//                 |
//                 v
//            record file --> test: the calls, their arguments, the names
//                            and the EVC_ values of their environment
//
// The tests check that the arguments are the settings of the runtime and
// the id of the station alone, that the token and the name of the station
// are in no argument, that the values reach the command in its
// environment, and that no setting of the service does.
//

#include "infrastructure/container_station_runtime.h"
#include "infrastructure/paths.h"
#include "infrastructure/station_profiles.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

namespace
{
    using ev_charging::application::StationRuntimeError;
    using ev_charging::application::StationToStart;
    using ev_charging::infrastructure::ContainerStationRuntime;
    using ev_charging::infrastructure::path_from_utf8;
    using ev_charging::infrastructure::path_to_utf8;

    // The station of the tests. Its name and token must reach no argument.
    //
    const std::string station_id = "st-7f3a";
    const std::string station_name = "station-01";
    const std::string station_token =
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";  // evc: not a secret
    const std::string station_url = "ws://host.containers.internal:8080/stations/st-7f3a/connection";

    // A setting of the service that must not reach the command.
    //
    const std::string admin_token = "test-admin-token";  // evc: not a secret

    // The image the runtime starts, and the one the fake command does not
    // have.
    //
    const std::string image = "ev-charging-station:dev";
    const std::string missing_image = "missing-image";

    // One call of the fake command: its arguments and its environment,
    // by name; the value is there only for the EVC_ variables.
    //
    struct Call
    {
        std::vector<std::string> arguments;
        std::map<std::string, std::optional<std::string>> variables;
    };

    // The built-in profile ac-22-type2 of the repository.
    //
    ev_charging::domain::StationProfile ac_22_profile()
    {
        const std::filesystem::path path = path_from_utf8( EVC_BUILT_IN_PROFILES ) / "ac-22-type2.json";
        std::ifstream file( path, std::ios::binary );
        const std::string content( ( std::istreambuf_iterator<char>( file ) ), std::istreambuf_iterator<char>() );

        return ev_charging::infrastructure::parse_station_profile( { path, content } );
    }

    // Sets a variable of the environment of the test program.
    //
    void set_variable( const std::string& name, const std::string& value )
    {
#ifdef _WIN32
        _putenv_s( name.c_str(), value.c_str() );
#else
        setenv( name.c_str(), value.c_str(), 1 );
#endif
    }

    // The record file and the log folder in a folder of the temporary
    // folder of the system, removed before and after each test, and the
    // administrator token set in the environment of the test program, as
    // the service has it.
    //
    class ContainerStationRuntimeTest : public testing::Test
    {
    protected:
        ContainerStationRuntimeTest()
        {
            std::error_code ignored;
            std::filesystem::remove_all( folder, ignored );
            std::filesystem::create_directories( folder );
            set_variable( "EVC_ADMIN_TOKEN", admin_token );
        }

        ~ContainerStationRuntimeTest() override
        {
            std::error_code ignored;
            std::filesystem::remove_all( folder, ignored );
        }

        // The runtime with the fake command, which gets the record file
        // as its first argument.
        //
        ContainerStationRuntime runtime( const std::string& image_name = image ) const
        {
            return ContainerStationRuntime(
                { EVC_FAKE_CONTAINER_COMMAND, path_to_utf8( record ) },
                image_name,
                []( const std::string& id )
                {
                    return "ws://host.containers.internal:8080/stations/" + id + "/connection";
                },
                folder / "logs" );
        }

        // The calls of the fake command so far, in order.
        //
        std::vector<Call> calls() const
        {
            std::vector<Call> found;
            std::ifstream file( record, std::ios::binary );
            std::string line;
            while ( std::getline( file, line ) )
            {
                if ( line == "call" )
                {
                    found.emplace_back();
                }
                else if ( line.rfind( "argument ", 0 ) == 0 && !found.empty() )
                {
                    found.back().arguments.push_back( line.substr( 9 ) );
                }
                else if ( line.rfind( "variable ", 0 ) == 0 && !found.empty() )
                {
                    const std::string variable = line.substr( 9 );
                    const std::size_t equals = variable.find( '=', 1 );
                    if ( equals == std::string::npos )
                    {
                        found.back().variables[variable] = std::nullopt;
                    }
                    else
                    {
                        found.back().variables[variable.substr( 0, equals )] = variable.substr( equals + 1 );
                    }
                }
            }

            return found;
        }

        // The calls after the first count of them.
        //
        std::vector<Call> calls_after( const std::size_t count ) const
        {
            const std::vector<Call> all = calls();
            return std::vector<Call>(
                all.begin() + static_cast<std::ptrdiff_t>( std::min( count, all.size() ) ), all.end() );
        }

        const std::filesystem::path folder = std::filesystem::temp_directory_path() / "evc-container-runtime-test";
        const std::filesystem::path record = folder / "calls.txt";
        const StationToStart station{ station_id, station_name, station_token, ac_22_profile() };
    };

    TEST_F( ContainerStationRuntimeTest, StartsTheContainerWithTheArgumentsOfTheSettingsAlone )
    {
        auto containers = runtime();
        containers.start( station );

        const std::vector<Call> made = calls();
        ASSERT_EQ( made.size(), 4u );

        // The network is looked for, made, and looked for again.
        EXPECT_EQ(
            made[0].arguments,
            ( std::vector<std::string>{ "network", "inspect", "--format", "{{.Name}}", "evc-stations" } ) );
        EXPECT_EQ(
            made[1].arguments,
            ( std::vector<std::string>{ "network", "create", "--label", "ev-charging=1", "evc-stations" } ) );
        EXPECT_EQ( made[2].arguments, made[0].arguments );

        const std::vector<std::string> expected = { "run",        "-d",
                                                    "--pull",     "never",
                                                    "--name",     "evc-st-7f3a",
                                                    "--label",    "ev-charging=1",
                                                    "--network",  "evc-stations",
                                                    "--add-host", "host.containers.internal:host-gateway",
                                                    "--memory",   "64m",
                                                    "--cpus",     "0.5",
                                                    "-e",         "EVC_STATION_ID",
                                                    "-e",         "EVC_SERVICE_URL",
                                                    "-e",         "EVC_STATION_TOKEN",
                                                    "-e",         "EVC_STATION_PROFILE",
                                                    image };
        EXPECT_EQ( made[3].arguments, expected );

        for ( const Call& call : made )
        {
            for ( const std::string& argument : call.arguments )
            {
                EXPECT_EQ( argument.find( station_token ), std::string::npos ) << argument;
                EXPECT_EQ( argument.find( station_name ), std::string::npos ) << argument;
            }
        }
    }

    TEST_F( ContainerStationRuntimeTest, GivesTheValuesInTheEnvironmentAndNoSettingOfTheService )
    {
        auto containers = runtime();
        containers.start( station );

        const std::vector<Call> made = calls();
        ASSERT_FALSE( made.empty() );
        const Call& run = made.back();
        EXPECT_EQ( run.variables.at( "EVC_STATION_ID" ), station_id );
        EXPECT_EQ( run.variables.at( "EVC_SERVICE_URL" ), station_url );
        EXPECT_EQ( run.variables.at( "EVC_STATION_TOKEN" ), station_token );
        ASSERT_TRUE( run.variables.count( "EVC_STATION_PROFILE" ) );
        EXPECT_NE( run.variables.at( "EVC_STATION_PROFILE" ).value_or( "" ).find( "ac-22-type2" ), std::string::npos );

        for ( const Call& call : made )
        {
            EXPECT_EQ( call.variables.count( "EVC_ADMIN_TOKEN" ), 0u );
            bool has_path = false;
            for ( const auto& [name, value] : call.variables )
            {
                has_path = has_path || name == "PATH" || name == "Path";
            }
            EXPECT_TRUE( has_path ) << "the command gets the other variables of the service";
        }
    }

    TEST_F( ContainerStationRuntimeTest, LooksForTheNetworkOnlyAtTheFirstStart )
    {
        auto containers = runtime();
        containers.start( station );
        const std::size_t before = calls().size();

        StationToStart second = station;
        second.id = "st-0b1c";
        containers.start( second );

        const std::vector<Call> made = calls_after( before );
        ASSERT_EQ( made.size(), 1u );
        EXPECT_EQ( made[0].arguments.front(), "run" );
    }

    TEST_F( ContainerStationRuntimeTest, StopsAndRemovesTheContainerOnce )
    {
        auto containers = runtime();
        containers.start( station );
        const std::size_t before = calls().size();

        containers.stop( station_id );
        const std::vector<Call> made = calls_after( before );
        ASSERT_EQ( made.size(), 2u );
        EXPECT_EQ( made[0].arguments, ( std::vector<std::string>{ "stop", "-t", "10", "evc-st-7f3a" } ) );
        EXPECT_EQ( made[1].arguments, ( std::vector<std::string>{ "rm", "evc-st-7f3a" } ) );

        // A station that is stopped already, or that the runtime did not
        // start, is left alone.
        containers.stop( station_id );
        containers.stop( "st-ffff" );
        EXPECT_EQ( calls().size(), before + 2 );
    }

    TEST_F( ContainerStationRuntimeTest, RemovesTheContainersLeftWhenItEnds )
    {
        std::size_t before = 0;
        {
            auto containers = runtime();
            containers.start( station );
            before = calls().size();
        }

        const std::vector<Call> made = calls_after( before );
        ASSERT_EQ( made.size(), 2u );
        EXPECT_EQ( made[0].arguments.front(), "stop" );
        EXPECT_EQ( made[1].arguments, ( std::vector<std::string>{ "rm", "evc-st-7f3a" } ) );
    }

    TEST_F( ContainerStationRuntimeTest, FailsWhenTheImageIsNotThereAndFreesTheName )
    {
        auto containers = runtime( missing_image );
        EXPECT_THROW( containers.start( station ), StationRuntimeError );

        const std::vector<Call> made = calls();
        ASSERT_FALSE( made.empty() );
        EXPECT_EQ( made.back().arguments, ( std::vector<std::string>{ "rm", "-f", "evc-st-7f3a" } ) );

        // The station did not start, so stop leaves it alone.
        const std::size_t before = made.size();
        containers.stop( station_id );
        EXPECT_EQ( calls().size(), before );
    }

    TEST_F( ContainerStationRuntimeTest, FailsWhenTheCommandIsNotThere )
    {
        ContainerStationRuntime containers(
            { path_to_utf8( folder / "missing-command" ) },
            image,
            []( const std::string& )
            {
                return station_url;
            },
            folder / "logs" );

        EXPECT_THROW( containers.start( station ), StationRuntimeError );
    }
}  // namespace
