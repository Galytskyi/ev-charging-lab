// Tests the station runtime of Windows with the real station program: the
// runtime starts ev-charging-station.exe against a real server of the service,
// the station comes online with its connectors available, its output is
// in its log file, and stop, the end of the runtime or a program that is
// not there leave no station process behind.
//
//   test --> StationList: st-7f3a, ac-22-type2, token
//        --> ProcessStationRuntime::start --> ev-charging-station.exe
//                 |  WebSocket, OCPP 1.6J
//                 v
//            server --> GET /v1/stations/st-7f3a: online, available
//
// On other systems the runtime starts nothing, and the test checks that it
// says so.
//

#include "application/language_settings.h"
#include "application/station_list.h"
#include "application/station_runtime.h"
#include "composition/service.h"
#include "infrastructure/paths.h"
#include "infrastructure/process_station_runtime.h"
#include "infrastructure/station_profiles.h"
#include "infrastructure/system_clock.h"
#include "running_server.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <gtest/gtest.h>
#include <httplib.h>
#include <iterator>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <system_error>
#include <thread>

#ifdef _WIN32
// tlhelp32.h needs the types of windows.h, so windows.h comes first.
// clang-format off
#include <windows.h>
#include <tlhelp32.h>
// clang-format on
#endif

namespace
{
    using ev_charging::application::StationRuntimeError;
    using ev_charging::application::StationToStart;
    using ev_charging::infrastructure::path_from_utf8;
    using ev_charging::infrastructure::ProcessStationRuntime;
    using ev_charging::test_support::RunningServer;
    using nlohmann::json;

    // The administrator token and the station of the tests.
    //
    const std::string admin_token = "test-admin-token";  // evc: not a secret
    const std::string station_token =
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";  // evc: not a secret
    const std::string station_id = "st-7f3a";

    // How long the station may take to be online after its start.
    //
    constexpr std::chrono::seconds online_time( 10 );

    // The built-in profile ac-22-type2 of the repository.
    //
    ev_charging::domain::StationProfile ac_22_profile()
    {
        const std::filesystem::path path = path_from_utf8( EVC_BUILT_IN_PROFILES ) / "ac-22-type2.json";
        std::ifstream file( path, std::ios::binary );
        const std::string content( ( std::istreambuf_iterator<char>( file ) ), std::istreambuf_iterator<char>() );

        return ev_charging::infrastructure::parse_station_profile( { path, content } );
    }

#ifdef _WIN32
    // Looks at the condition every tenth of a second until it holds or the
    // time passes; gives whether it holds. Only the tests that start real
    // station processes on Windows wait, so on other systems it is left
    // out: GCC warns about a function that nothing calls.
    //
    bool wait_until( const std::chrono::milliseconds time, const std::function<bool()>& condition )
    {
        const auto end = std::chrono::steady_clock::now() + time;
        while ( !condition() )
        {
            if ( std::chrono::steady_clock::now() >= end )
            {
                return false;
            }
            std::this_thread::sleep_for( std::chrono::milliseconds( 100 ) );
        }

        return true;
    }

    // How many processes of ev-charging-station.exe this test program started
    // and are still running.
    //
    int station_processes()
    {
        const HANDLE snapshot = CreateToolhelp32Snapshot( TH32CS_SNAPPROCESS, 0 );
        if ( snapshot == INVALID_HANDLE_VALUE )
        {
            return -1;
        }

        int count = 0;
        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof( entry );
        for ( BOOL found = Process32FirstW( snapshot, &entry ); found; found = Process32NextW( snapshot, &entry ) )
        {
            if ( entry.th32ParentProcessID == GetCurrentProcessId() &&
                 _wcsicmp( entry.szExeFile, L"ev-charging-station.exe" ) == 0 )
            {
                ++count;
            }
        }
        CloseHandle( snapshot );

        return count;
    }

    // True when no process of ev-charging-station.exe of this test program is
    // left within a second. A process that has ended may still be listed
    // for a moment, while another program, such as a virus scanner, holds
    // a handle to it.
    //
    bool no_station_process_left()
    {
        return wait_until(
            std::chrono::seconds( 1 ),
            []
            {
                return station_processes() == 0;
            } );
    }
#endif

    // The server of the service with the station of the tests in its list,
    // on a free port, and the runtime that starts its program, with the
    // output in a folder of the temporary folder of the system.
    //
    class ProcessStationRuntimeTest : public testing::Test
    {
    protected:
        ProcessStationRuntimeTest()
        {
            std::error_code ignored;
            std::filesystem::remove_all( log_folder, ignored );
            EXPECT_EQ(
                stations.add( station_id, "station-01", station_token, ac_22_profile() ),
                ev_charging::application::AddResult::added );
        }

        ~ProcessStationRuntimeTest() override
        {
            runtime.reset();
            std::error_code ignored;
            std::filesystem::remove_all( log_folder, ignored );
        }

        // The runtime with the program given, and the time its stop waits
        // for a process to end by itself.
        //
        std::unique_ptr<ProcessStationRuntime> runtime_of(
            const std::filesystem::path& program,
            const std::chrono::milliseconds stop_grace = ev_charging::application::stop_grace_period ) const
        {
            return std::make_unique<ProcessStationRuntime>(
                program,
                [this]( const std::string& id )
                {
                    return server.station_url( id );
                },
                log_folder,
                stop_grace );
        }

        // True when GET /v1/stations/st-7f3a shows the station online with
        // every connector available.
        //
        bool online_and_available() const
        {
            const httplib::Result reply = server.send( "GET", "/v1/stations/" + station_id, "Bearer " + admin_token );
            if ( !reply || reply->status != 200 )
            {
                return false;
            }

            const json shown = json::parse( reply->body );
            if ( shown["state"] != "online" )
            {
                return false;
            }
            for ( const json& connector : shown["connectors"] )
            {
                if ( connector["state"] != "available" )
                {
                    return false;
                }
            }

            return true;
        }

        // The output of the station so far.
        //
        std::string output() const
        {
            std::ifstream file( log_folder / "st-7f3a.log", std::ios::binary );
            return std::string( std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() );
        }

        const std::filesystem::path log_folder =
            std::filesystem::temp_directory_path() / "evc-process-runtime-test" / "logs" / "stations";
        ev_charging::infrastructure::SystemClock clock;
        ev_charging::application::StationList stations{ clock };
        ev_charging::test_support::NoStationStarter no_starter{ stations };
        ev_charging::application::LanguageSettings languages{ std::vector<std::string>() };
        RunningServer server{
            ev_charging::composition::build_router(
                std::filesystem::path(),
                admin_token,
                {},
                stations,
                no_starter.starter,
                no_starter.stopper,
                languages ),
            ev_charging::composition::build_station_connections( stations ) };
        std::unique_ptr<ProcessStationRuntime> runtime = runtime_of( path_from_utf8( EVC_STATION_PROGRAM ) );
        const StationToStart station{ station_id, "station-01", station_token, ac_22_profile() };
    };

#ifdef _WIN32
    // The started program comes online within 10 seconds with both
    // connectors available; its output is in its log file without the
    // token. Nobody asked the station to end, so it keeps its connection:
    // stop waits the grace period, here 1 second, and then ends the
    // process by force.
    //
    TEST_F( ProcessStationRuntimeTest, StartsAStationThatComesOnlineAndStopsIt )
    {
        ASSERT_TRUE( server.bound() );
        constexpr std::chrono::milliseconds short_grace( 1000 );
        runtime = runtime_of( path_from_utf8( EVC_STATION_PROGRAM ), short_grace );

        runtime->start( station );

        EXPECT_TRUE( wait_until(
            online_time,
            [this]
            {
                return online_and_available();
            } ) )
            << output();
        EXPECT_EQ( station_processes(), 1 );

        const auto stop_began = std::chrono::steady_clock::now();
        runtime->stop( station_id );

        // Windows ends a wait with a time limit on a tick of its timer, so
        // by steady_clock the wait may end a little before the limit (a run
        // measured 999.6 ms for 1000 ms). The check is that stop waited the
        // grace period instead of returning at once, so it allows this much
        // less.
        constexpr std::chrono::milliseconds timer_tolerance( 100 );
        EXPECT_GE( std::chrono::steady_clock::now() - stop_began, short_grace - timer_tolerance );
        EXPECT_TRUE( no_station_process_left() );
        EXPECT_NE( output().find( "BootNotification" ), std::string::npos ) << output();
        EXPECT_EQ( output().find( station_token ), std::string::npos );
    }

    // A station the service stops loses its token, the server closes its
    // connection with code 1000, and the program ends by itself: stop
    // returns long before the grace period of 10 s, and the output says
    // why the program ended.
    //
    TEST_F( ProcessStationRuntimeTest, StopsAStationThatTheServiceAskedToEnd )
    {
        ASSERT_TRUE( server.bound() );
        runtime->start( station );
        ASSERT_TRUE( wait_until(
            online_time,
            [this]
            {
                return online_and_available();
            } ) )
            << output();

        const auto stop_began = std::chrono::steady_clock::now();
        EXPECT_EQ( stations.begin_stop( station_id ).result, ev_charging::application::StopResult::stopping );
        runtime->stop( station_id );

        EXPECT_LT( std::chrono::steady_clock::now() - stop_began, std::chrono::seconds( 5 ) );
        EXPECT_TRUE( no_station_process_left() );
        EXPECT_NE( output().find( "code 1000" ), std::string::npos ) << output();
    }

    // The end of the runtime ends every station process it started.
    //
    TEST_F( ProcessStationRuntimeTest, EndsItsProcessesWhenItEnds )
    {
        runtime->start( station );
        EXPECT_EQ( station_processes(), 1 );

        runtime.reset();

        EXPECT_TRUE( no_station_process_left() );
    }

    // A program that is not there cannot be started: the error names it.
    //
    TEST_F( ProcessStationRuntimeTest, FailsWhenTheProgramIsNotThere )
    {
        runtime = runtime_of( log_folder / "missing" / "ev-charging-station.exe" );

        try
        {
            runtime->start( station );
            FAIL() << "the start did not fail";
        }
        catch ( const StationRuntimeError& error )
        {
            EXPECT_NE( std::string( error.what() ).find( "missing" ), std::string::npos ) << error.what();
            EXPECT_EQ( std::string( error.what() ).find( station_token ), std::string::npos );
        }
        EXPECT_EQ( station_processes(), 0 );
    }
#else
    // On other systems every start fails and says why.
    //
    TEST_F( ProcessStationRuntimeTest, StartsNothingOutsideWindows )
    {
        EXPECT_THROW( runtime->start( station ), StationRuntimeError );
    }
#endif
}  // namespace
