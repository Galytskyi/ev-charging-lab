#include "infrastructure/container_station_runtime.h"

#include "infrastructure/paths.h"
#include "infrastructure/station_profiles.h"
#include "text/log.h"

#include <algorithm>
#include <cctype>
#include <system_error>
#include <utility>

namespace ev_charging::infrastructure
{
    namespace
    {
        // The variables the station program reads its settings from; the
        // container gets them from the environment of the command.
        //
        constexpr std::string_view station_id_variable = "EVC_STATION_ID";
        constexpr std::string_view service_url_variable = "EVC_SERVICE_URL";
        constexpr std::string_view station_token_variable = "EVC_STATION_TOKEN";
        constexpr std::string_view station_profile_variable = "EVC_STATION_PROFILE";

        // The prefix of the variables of the service, which the command
        // does not get.
        //
        constexpr std::string_view service_variable_prefix = "EVC_";

        // The limits of one station container: the station program needs
        // a few megabytes and little time of a processor.
        //
        constexpr std::string_view memory_limit = "64m";
        constexpr std::string_view processor_limit = "0.5";

        // The prefix of the name of a station container.
        //
        constexpr std::string_view container_prefix = "evc-";

        // Whether the name of a variable starts with EVC_, in any case:
        // Windows does not tell the case of a name.
        //
        bool is_service_variable( const std::string& name )
        {
            if ( name.size() < service_variable_prefix.size() )
            {
                return false;
            }

            return std::equal(
                service_variable_prefix.begin(),
                service_variable_prefix.end(),
                name.begin(),
                []( const char expected, const char given )
                {
                    return expected == std::toupper( static_cast<unsigned char>( given ) );
                } );
        }

        // The variables of the service the command gets: all but the
        // settings of the service.
        //
        EnvironmentVariables command_variables()
        {
            EnvironmentVariables variables = environment_of_service();
            variables.erase(
                std::remove_if(
                    variables.begin(),
                    variables.end(),
                    []( const auto& variable )
                    {
                        return is_service_variable( variable.first );
                    } ),
                variables.end() );

            return variables;
        }
    }  // namespace

    std::string station_container_name( const std::string_view station_id )
    {
        return std::string( container_prefix ) + std::string( station_id );
    }

    ContainerStationRuntime::ContainerStationRuntime(
        std::vector<std::string> command,
        std::string image,
        ContainerStationUrl station_url,
        std::filesystem::path log_folder )
        : command_( std::move( command ) ), image_( std::move( image ) ), station_url_( std::move( station_url ) ),
          log_folder_( std::move( log_folder ) ), command_environment_( command_variables() )
    {
    }

    ContainerStationRuntime::~ContainerStationRuntime()
    {
        const std::lock_guard<std::mutex> lock( mutex_ );
        for ( const std::string& station_id : containers_ )
        {
            try
            {
                remove_container( station_id );
            }
            catch ( const application::StationRuntimeError& error )
            {
                text::write_log( text::LogLevel::error, error.what() );
            }
        }
        containers_.clear();
    }

    void ContainerStationRuntime::start( const application::StationToStart& station )
    {
        std::error_code error;
        std::filesystem::create_directories( log_folder_, error );
        if ( error )
        {
            throw application::StationRuntimeError(
                "the folder " + path_to_utf8( log_folder_ ) +
                " of the output of the container command cannot be made: " + error.message() );
        }

        const std::filesystem::path output_file = log_file( station.id );
        {
            const std::lock_guard<std::mutex> lock( network_mutex_ );
            make_network( output_file );
        }

        const EnvironmentVariables station_variables = {
            { std::string( station_id_variable ), station.id },
            { std::string( service_url_variable ), station_url_( station.id ) },
            { std::string( station_token_variable ), station.token },
            { std::string( station_profile_variable ), station_profile_text( station.profile ) } };

        const std::string name = station_container_name( station.id );
        const std::vector<std::string> arguments = { "run",        "-d",
                                                     "--pull",     "never",
                                                     "--name",     name,
                                                     "--label",    std::string( project_label ),
                                                     "--network",  std::string( station_network ),
                                                     "--add-host", std::string( container_host_name ) + ":host-gateway",
                                                     "--memory",   std::string( memory_limit ),
                                                     "--cpus",     std::string( processor_limit ),
                                                     "-e",         std::string( station_id_variable ),
                                                     "-e",         std::string( service_url_variable ),
                                                     "-e",         std::string( station_token_variable ),
                                                     "-e",         std::string( station_profile_variable ),
                                                     image_ };

        const int code = run( arguments, station_variables, output_file );
        if ( code != 0 )
        {
            // A container that was made but did not start is removed, so the
            // name is free again; whether that works is in the output file.
            run( { "rm", "-f", name }, {}, output_file );
            throw application::StationRuntimeError(
                "the container command " + command_.front() + " run for station " + station.id + " ended with code " +
                std::to_string( code ) + "; its output is in " + path_to_utf8( output_file ) );
        }

        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            containers_.insert( station.id );
        }

        text::write_log(
            text::LogLevel::info,
            "station " + station.id + " (" + station.name + ") started as container " + name + " of image " + image_ +
                "; the output of the container command goes to " + path_to_utf8( output_file ) );
    }

    void ContainerStationRuntime::stop( const std::string_view station_id )
    {
        // The container leaves the set before the command runs, so the
        // mutex is not held for up to 10 s while other stations start and
        // stop.
        std::string id;
        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            const auto found = containers_.find( station_id );
            if ( found == containers_.end() )
            {
                return;
            }

            id = *found;
            containers_.erase( found );
        }

        remove_container( id );
    }

    int ContainerStationRuntime::run(
        const std::vector<std::string>& arguments,
        const EnvironmentVariables& station_variables,
        const std::filesystem::path& output_file ) const
    {
        if ( command_.empty() )
        {
            throw application::StationRuntimeError( "the container command is empty" );
        }

        Command command;
        command.program = command_.front();
        command.arguments.assign( command_.begin() + 1, command_.end() );
        command.arguments.insert( command.arguments.end(), arguments.begin(), arguments.end() );
        command.environment = command_environment_;
        command.environment.insert( command.environment.end(), station_variables.begin(), station_variables.end() );
        command.output_file = output_file;
        command.append_output = true;

        try
        {
            return run_command( command );
        }
        catch ( const CommandError& failure )
        {
            throw application::StationRuntimeError( failure.what() );
        }
    }

    void ContainerStationRuntime::make_network( const std::filesystem::path& output_file )
    {
        if ( network_ready_ )
        {
            return;
        }

        const std::string network( station_network );
        const std::vector<std::string> inspect = { "network", "inspect", "--format", "{{.Name}}", network };
        if ( run( inspect, {}, output_file ) != 0 )
        {
            // Another service may make the network at the same time; then
            // the create fails, and the network is there all the same.
            run( { "network", "create", "--label", std::string( project_label ), network }, {}, output_file );
            if ( run( inspect, {}, output_file ) != 0 )
            {
                throw application::StationRuntimeError(
                    "the container network " + network + " cannot be made; the output of " + command_.front() +
                    " is in " + path_to_utf8( output_file ) );
            }
            text::write_log( text::LogLevel::info, "the container network " + network + " is made" );
        }

        network_ready_ = true;
    }

    void ContainerStationRuntime::remove_container( const std::string& station_id ) const
    {
        // stop sends SIGTERM, on which the station program closes its
        // connection and exits, and kills the container when it is still
        // there after the grace period. A container that has ended already
        // is no failure for stop; the rm that follows says whether the
        // container is gone.
        const std::filesystem::path output_file = log_file( station_id );
        const std::string name = station_container_name( station_id );
        const std::string grace_seconds = std::to_string( application::stop_grace_period.count() );
        run( { "stop", "-t", grace_seconds, name }, {}, output_file );
        const int code = run( { "rm", name }, {}, output_file );
        if ( code != 0 )
        {
            throw application::StationRuntimeError(
                "the container " + name + " cannot be removed: " + command_.front() + " rm ended with code " +
                std::to_string( code ) + "; its output is in " + path_to_utf8( output_file ) );
        }

        text::write_log( text::LogLevel::info, "station " + station_id + ": the container " + name + " is removed" );
    }

    std::filesystem::path ContainerStationRuntime::log_file( const std::string& station_id ) const
    {
        return log_folder_ / path_from_utf8( station_id + ".log" );
    }
}  // namespace ev_charging::infrastructure
