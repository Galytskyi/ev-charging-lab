#include "infrastructure/process_station_runtime.h"

#include "infrastructure/paths.h"
#include "infrastructure/station_profiles.h"
#include "text/log.h"

#include <optional>
#include <system_error>
#include <utility>

#ifdef _WIN32
#include "text/text_windows.h"

#include <vector>
#include <windows.h>
#endif

namespace ev_charging::infrastructure
{
    namespace
    {
#ifdef _WIN32
        // The variables the station program reads its settings from.
        //
        constexpr std::string_view station_id_variable = "EVC_STATION_ID";
        constexpr std::string_view service_url_variable = "EVC_SERVICE_URL";
        constexpr std::string_view station_token_variable = "EVC_STATION_TOKEN";
        constexpr std::string_view station_profile_variable = "EVC_STATION_PROFILE";

        // The name of the file of the output of a station: "st-7f3a.log".
        //
        std::filesystem::path log_file_name( const std::string& station_id )
        {
            return path_from_utf8( station_id + ".log" );
        }

        // The variables of the service that a station process gets too:
        // without SystemRoot the network of the process does not work, and
        // PATH, TEMP and TMP are where Windows looks for libraries and
        // temporary files.
        //
        constexpr const wchar_t* inherited_variables[] = { L"SystemRoot", L"PATH", L"TEMP", L"TMP" };

        // How long the runtime waits for a process it ended by force to be
        // gone.
        //
        constexpr std::chrono::milliseconds end_wait( 5000 );

        // The error of a failed Windows call, for the log: what was done
        // and the code of Windows. The caller takes the code from
        // GetLastError before it builds the text of the action.
        //
        application::StationRuntimeError windows_failure( const std::string& action, const DWORD code )
        {
            return application::StationRuntimeError( action + " (error " + std::to_string( code ) + ")" );
        }

        // The variables of a station process: the settings of the station
        // and the variables of the service it needs.
        //
        EnvironmentVariables
        station_variables( const application::StationToStart& station, const std::string& service_url )
        {
            EnvironmentVariables variables = {
                { std::string( station_id_variable ), station.id },
                { std::string( service_url_variable ), service_url },
                { std::string( station_token_variable ), station.token },
                { std::string( station_profile_variable ), station_profile_text( station.profile ) } };

            for ( const wchar_t* name : inherited_variables )
            {
                const DWORD size = GetEnvironmentVariableW( name, nullptr, 0 );
                if ( size == 0 )
                {
                    continue;
                }

                std::wstring value( size, L'\0' );
                const DWORD length = GetEnvironmentVariableW( name, value.data(), size );
                value.resize( length );
                variables.emplace_back( text::utf16_to_utf8( name ), text::utf16_to_utf8( value ) );
            }

            return variables;
        }
#endif
    }  // namespace

#ifdef _WIN32
    ProcessStationRuntime::ProcessStationRuntime(
        std::filesystem::path program,
        StationUrl station_url,
        std::filesystem::path log_folder,
        const std::chrono::milliseconds stop_grace )
        : program_( std::move( program ) ), station_url_( std::move( station_url ) ),
          log_folder_( std::move( log_folder ) ), stop_grace_( stop_grace )
    {
        // A job object that ends its processes when its last handle is
        // closed; the service holds the only one.
        job_ = CreateJobObjectW( nullptr, nullptr );
        if ( job_ == nullptr )
        {
            job_failure_ = windows_failure( "the job object of the stations cannot be made", GetLastError() ).what();
            return;
        }

        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if ( !SetInformationJobObject( job_, JobObjectExtendedLimitInformation, &limits, sizeof( limits ) ) )
        {
            job_failure_ = windows_failure( "the job object of the stations cannot be set up", GetLastError() ).what();
            CloseHandle( job_ );
            job_ = nullptr;
        }
    }

    ProcessStationRuntime::~ProcessStationRuntime()
    {
        const std::lock_guard<std::mutex> lock( mutex_ );
        for ( auto& [station_id, process] : processes_ )
        {
            end_process( process );
        }
        processes_.clear();

        if ( job_ != nullptr )
        {
            CloseHandle( job_ );
        }
    }

    void ProcessStationRuntime::start( const application::StationToStart& station )
    {
        if ( job_ == nullptr )
        {
            throw application::StationRuntimeError( job_failure_ );
        }

        std::error_code error;
        std::filesystem::create_directories( log_folder_, error );
        if ( error )
        {
            throw application::StationRuntimeError(
                "the folder " + path_to_utf8( log_folder_ ) +
                " of the station output cannot be made: " + error.message() );
        }

        // The program gets no argument: nothing of the request is on its
        // command line. It runs in its own folder, and its output and its
        // errors go to the log file of the station.
        const std::filesystem::path log_file = log_folder_ / log_file_name( station.id );
        Command command;
        command.program = path_to_utf8( program_ );
        command.environment = station_variables( station, station_url_( station.id ) );
        command.output_file = log_file;
        command.folder = program_.parent_path();

        ChildProcess process;
        try
        {
            process = start_command( command, job_ );
        }
        catch ( const CommandError& failure )
        {
            throw application::StationRuntimeError( failure.what() );
        }

        const unsigned long process_id = process.id();
        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            const auto old = processes_.find( station.id );
            if ( old != processes_.end() )
            {
                end_process( old->second );
                processes_.erase( old );
            }
            processes_.emplace( station.id, std::move( process ) );
        }

        text::write_log(
            text::LogLevel::info,
            "station " + station.id + " (" + station.name + ") started as process " + std::to_string( process_id ) +
                "; its output goes to " + path_to_utf8( log_file ) );
    }

    void ProcessStationRuntime::stop( const std::string_view station_id )
    {
        // The process leaves the map before the wait, so the mutex is not
        // held for up to 10 s while other stations start and stop.
        ChildProcess process;
        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            const auto found = processes_.find( station_id );
            if ( found == processes_.end() )
            {
                return;
            }

            process = std::move( found->second );
            processes_.erase( found );
        }

        const std::string id( station_id );
        std::optional<int> exit_code;
        try
        {
            exit_code = process.wait_for( stop_grace_ );
        }
        catch ( const CommandError& failure )
        {
            text::write_log( text::LogLevel::error, failure.what() );
        }

        if ( exit_code )
        {
            text::write_log(
                text::LogLevel::info,
                "station " + id + ": its process " + std::to_string( process.id() ) + " ended by itself with code " +
                    std::to_string( *exit_code ) );
            return;
        }

        text::write_log(
            text::LogLevel::info,
            "station " + id + ": its process " + std::to_string( process.id() ) + " did not end within " +
                std::to_string( stop_grace_.count() ) + " ms and is ended by force" );
        end_process( process );
    }

    void ProcessStationRuntime::end_process( ChildProcess& process )
    {
        // A process that has ended already is no failure, and one that does
        // not end in time is left to the job object.
        process.terminate();
        try
        {
            process.wait_for( end_wait );
        }
        catch ( const CommandError& failure )
        {
            text::write_log( text::LogLevel::error, failure.what() );
        }
    }
#else
    ProcessStationRuntime::ProcessStationRuntime(
        std::filesystem::path program,
        StationUrl station_url,
        std::filesystem::path log_folder,
        const std::chrono::milliseconds stop_grace )
        : program_( std::move( program ) ), station_url_( std::move( station_url ) ),
          log_folder_( std::move( log_folder ) ), stop_grace_( stop_grace ),
          job_failure_( "stations run as processes only on Windows" )
    {
    }

    ProcessStationRuntime::~ProcessStationRuntime() = default;

    void ProcessStationRuntime::start( const application::StationToStart& )
    {
        throw application::StationRuntimeError( job_failure_ );
    }

    void ProcessStationRuntime::stop( const std::string_view )
    {
    }

    void ProcessStationRuntime::end_process( ChildProcess& )
    {
    }
#endif
}  // namespace ev_charging::infrastructure
