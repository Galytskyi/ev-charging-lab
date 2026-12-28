#include "composition/service.h"

#include "composition/command_line.h"
#include "composition/mcp_routes.h"
#include "domain/station_log_event.h"
#include "domain/version.h"
#include "http/admin_token.h"
#include "http/languages.h"
#include "http/replies.h"
#include "http/server.h"
#include "http/start_station.h"
#include "http/static_files.h"
#include "infrastructure/container_station_runtime.h"
#include "infrastructure/folder_files.h"
#include "infrastructure/locales.h"
#include "infrastructure/paths.h"
#include "infrastructure/periodic_task.h"
#include "infrastructure/process_station_runtime.h"
#include "infrastructure/station_messages.h"
#include "infrastructure/stop_signal.h"
#include "infrastructure/system_clock.h"
#include "infrastructure/system_random.h"
#include "ocpp/protocol_1_6.h"
#include "text/log.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace ev_charging::composition
{
    namespace
    {
        // The address and the port of the server as the log shows them:
        // "0.0.0.0:8080".
        //
        std::string address_text( const std::uint16_t port )
        {
            return std::string( http::listen_address ) + ":" + std::to_string( port );
        }

        // The path of the page without the slash at the end; it is sent to
        // the path with the slash, under which the page files are.
        //
        constexpr std::string_view page_path = "/ui";

        // The prefix of the paths of the page files.
        //
        constexpr std::string_view page_prefix = "/ui/";

        // The path of the languages of the page and their setting.
        //
        constexpr std::string_view languages_path = "/v1/languages";

        // The path of the list of station profiles.
        //
        constexpr std::string_view station_profiles_path = "/v1/station-profiles";

        // The path of the list of stations, and the prefix of the path of
        // one station, which ends with its id.
        //
        constexpr std::string_view stations_path = "/v1/stations";
        constexpr std::string_view station_prefix = "/v1/stations/";

        // The end of the path of the event log of a station, after its id:
        // /v1/stations/st-7f3a/events. An id never holds a slash, so a
        // path with this end is always the log and never a station.
        //
        constexpr std::string_view station_events_suffix = "/events";

        // True when the text ends with the end given.
        //
        bool ends_with( const std::string_view text, const std::string_view end )
        {
            return text.size() >= end.size() && text.substr( text.size() - end.size() ) == end;
        }

        // How often the service applies the timeouts of the stations:
        // every second, so a station becomes failed or offline at most a
        // second after its timeout.
        //
        constexpr std::chrono::seconds timeout_check_period{ 1 };

        // The folder of the output of the stations, next to the program:
        // logs/stations/st-7f3a.log.
        //
        std::filesystem::path station_log_folder( const std::filesystem::path& program_folder )
        {
            return program_folder / "logs" / "stations";
        }

        // The URL a station connects to on the host of the service at the
        // port of the settings: ws://<host>:<port>/stations/<id>/connection.
        //
        std::function<std::string( const std::string& )>
        station_url_on( const std::string_view host, const std::uint16_t port )
        {
            const std::string service_address = "ws://" + std::string( host ) + ":" + std::to_string( port );

            return [service_address]( const std::string& station_id )
            {
                return service_address + std::string( http::station_connection_prefix ) + station_id +
                       std::string( http::station_connection_suffix );
            };
        }

        // The station runtime the settings pick. A station process connects
        // to the service on this computer, a station container to the host
        // of its container, both at the port of the settings.
        //
        std::unique_ptr<application::IStationRuntime>
        make_station_runtime( const Settings& settings, const std::filesystem::path& program_folder )
        {
            if ( settings.station_runtime == StationRuntimeKind::container )
            {
                return std::make_unique<infrastructure::ContainerStationRuntime>(
                    settings.container_command,
                    settings.station_image,
                    station_url_on( infrastructure::container_host_name, settings.port ),
                    station_log_folder( program_folder ) );
            }

            return std::make_unique<infrastructure::ProcessStationRuntime>(
                settings.station_executable,
                station_url_on( http::local_address, settings.port ),
                station_log_folder( program_folder ) );
        }

        // Writes the end of the stop of a station to the log: it has left
        // the list, and its program has ended, or what failed.
        //
        void log_stopped_station( const application::StationStopped& stopped )
        {
            if ( stopped.failure.empty() )
            {
                text::write_log(
                    text::LogLevel::info, "station " + stopped.station_id + " is stopped and has left the list" );
                return;
            }

            text::write_log(
                text::LogLevel::error,
                "station " + stopped.station_id +
                    " has left the list, but its program cannot be ended: " + stopped.failure );
        }

        // Stops every station of the list through the use case and waits
        // until each has left the list: the same path as a DELETE of each
        // station. The changes of the states go to the log.
        //
        void stop_every_station( application::StationStopper& stopper )
        {
            for ( const application::StateChange& change : stopper.stop_all() )
            {
                infrastructure::log_state_change( change );
            }
            stopper.wait_until_done();
        }

        // Reads the translation files of the page, in the folder
        // locales_folder_name of page_folder, and gives the languages that
        // are available. Each file that is skipped gets an ERROR line in
        // the log with its name and the reason, and one line names the
        // languages. Without page_folder no language is available.
        //
        std::vector<std::string> read_available_languages( const std::filesystem::path& page_folder )
        {
            if ( page_folder.empty() )
            {
                text::write_log(
                    text::LogLevel::error, "the folder of the page is unknown, so no language is available" );
                return {};
            }

            const std::filesystem::path folder = page_folder / locales_folder_name;
            const infrastructure::Locales locales = infrastructure::read_locales( folder );
            for ( const std::string& problem : locales.problems )
            {
                text::write_log( text::LogLevel::error, problem );
            }

            std::string line = "languages in " + infrastructure::path_to_utf8( folder ) + ":";
            for ( std::size_t place = 0; place < locales.languages.size(); ++place )
            {
                line += place == 0 ? " " : ", ";
                line += locales.languages[place];
            }
            if ( locales.languages.empty() )
            {
                line += " none";
            }
            text::write_log( text::LogLevel::info, line );

            return locales.languages;
        }
    }  // namespace

    std::string server_name()
    {
        return "EVChargingLab/" + std::string( domain::product_version() );
    }

    http::Router build_router(
        const std::filesystem::path& page_folder,
        const std::string& admin_token,
        std::vector<domain::StationProfile> profiles,
        const application::StationList& stations,
        application::StationStarter& starter,
        application::StationStopper& stopper,
        application::LanguageSettings& languages,
        std::vector<http::McpTool> mcp_tools )
    {
        http::Router router(
            []( const std::string_view message )
            {
                text::write_log( text::LogLevel::error, message );
            } );
        router.add_guard( api_prefix, http::admin_token_guard( admin_token ) );
        add_mcp_routes( router, admin_token, std::move( mcp_tools ) );
        router.add_route(
            "GET",
            languages_path,
            [&languages]( const http::Request& )
            {
                return http::languages_reply( languages.languages() );
            } );
        router.add_route(
            "PUT",
            languages_path,
            [&languages]( const http::Request& request )
            {
                domain::LanguageSetting setting;
                try
                {
                    setting = http::read_languages_body( request.body );
                }
                catch ( const http::BodyError& error )
                {
                    return http::invalid_body_reply( error );
                }

                // The reply holds the setting of this request, also when
                // another request changes it a moment later.
                const domain::LanguageCheck check = languages.change( setting );
                if ( check.problem != domain::LanguageProblem::none )
                {
                    return http::language_problem_reply( check, languages.available(), setting );
                }

                std::string allowed;
                for ( const std::string& code : setting.allowed )
                {
                    allowed += ( allowed.empty() ? "" : ", " ) + code;
                }
                text::write_log(
                    text::LogLevel::info,
                    "users may pick the languages " + allowed + " now; the default is " + setting.default_language );

                return http::languages_reply( application::Languages{ languages.available(), setting } );
            } );
        router.add_route(
            "GET",
            station_profiles_path,
            [profiles = std::move( profiles )]( const http::Request& )
            {
                return http::station_profiles_reply( profiles );
            } );
        router.add_route(
            "GET",
            stations_path,
            [&stations]( const http::Request& )
            {
                return http::stations_reply( stations.stations() );
            } );
        router.add_route(
            "POST",
            stations_path,
            [&starter]( const http::Request& request )
            {
                http::StartStationBody body;
                try
                {
                    body = http::read_start_station_body( request.body );
                }
                catch ( const http::BodyError& error )
                {
                    return http::invalid_body_reply( error );
                }

                const application::StartOutcome outcome = starter.start( body.name, body.profile, body.location );
                if ( outcome.result == application::StartResult::runtime_unavailable )
                {
                    text::write_log(
                        text::LogLevel::error,
                        "station " + body.name + " cannot be started: " + outcome.runtime_failure );
                }

                return http::start_station_reply( outcome, body );
            } );
        router.add_prefix_route(
            "GET",
            station_prefix,
            [&stations]( const http::Request& request )
            {
                // The path is one station, /v1/stations/st-7f3a, or its
                // event log, /v1/stations/st-7f3a/events.
                const std::string rest = request.path.substr( station_prefix.size() );
                if ( ends_with( rest, station_events_suffix ) )
                {
                    const std::string station_id = rest.substr( 0, rest.size() - station_events_suffix.size() );
                    const std::optional<std::vector<domain::StationLogEvent>> events = stations.events_of( station_id );
                    if ( !events )
                    {
                        return http::station_not_found_reply( station_id );
                    }

                    return http::station_events_reply( station_id, *events );
                }

                const std::string& station_id = rest;
                const std::optional<application::Station> station = stations.find( station_id );
                if ( !station )
                {
                    return http::station_not_found_reply( station_id );
                }

                return http::station_reply( *station );
            } );
        router.add_prefix_route(
            "DELETE",
            station_prefix,
            [&stopper]( const http::Request& request )
            {
                const std::string station_id = request.path.substr( station_prefix.size() );
                const application::StopOutcome outcome = stopper.stop( station_id );
                if ( outcome.result == application::StopResult::not_found )
                {
                    return http::station_not_found_reply( station_id );
                }
                if ( outcome.result == application::StopResult::busy )
                {
                    return http::station_busy_reply( station_id );
                }

                infrastructure::log_state_change( *outcome.change );

                return http::station_stopping_reply( *outcome.station );
            } );
        router.add_route(
            "GET",
            "/health",
            []( const http::Request& )
            {
                return http::health_reply( domain::product_version() );
            } );
        router.add_route(
            "GET",
            page_path,
            []( const http::Request& )
            {
                return http::redirect_reply( page_prefix );
            } );
        router.add_prefix_route(
            "GET",
            page_prefix,
            [page_folder]( const http::Request& request )
            {
                const std::string_view path_in_folder = std::string_view( request.path ).substr( page_prefix.size() );

                return http::page_file_reply(
                    path_in_folder,
                    [&page_folder]( const std::string& relative_path )
                    {
                        return infrastructure::read_file_in_folder( page_folder, relative_path );
                    } );
            } );

        return router;
    }

    http::StationConnections build_station_connections( application::StationList& stations )
    {
        // The protocol keeps no state, and the answers keep none of their
        // own, so one of each serves every connection; the functions of
        // the connections share them.
        const auto protocol = std::make_shared<ocpp::Ocpp16Protocol>();
        const auto messages = std::make_shared<infrastructure::StationMessages>( *protocol, stations );

        http::StationConnections connections;
        connections.subprotocol = std::string( protocol->subprotocol() );
        connections.station_token = [&stations]( const std::string& station_id )
        {
            return stations.token_of( station_id );
        };
        connections.answer = [protocol, messages]( const std::string& station_id, const std::string& message )
        {
            return messages->answer( station_id, message );
        };
        connections.log = []( const std::string_view line )
        {
            text::write_log( text::LogLevel::info, line );
        };

        return connections;
    }

    int run_service(
        const Settings& settings,
        const std::vector<domain::StationProfile>& profiles,
        const std::vector<http::McpTool>& mcp_tools )
    {
        using text::LogLevel;
        using text::write_log;

        // Without the folder of the program the page files cannot be
        // found; the service still answers, and every page file is 404.
        // The output of the stations goes then to logs/stations in the
        // current folder.
        std::filesystem::path program_folder;
        try
        {
            program_folder = infrastructure::program_folder();
        }
        catch ( const std::system_error& error )
        {
            write_log(
                LogLevel::error,
                std::string( "the folder of the program is unknown, so the page files cannot be found: " ) +
                    error.what() );
        }
        const std::filesystem::path page_folder =
            program_folder.empty() ? std::filesystem::path() : program_folder / page_folder_name;
        application::LanguageSettings languages( read_available_languages( page_folder ) );

        // The stations of the service. They are put in the list when the
        // service starts them; until then the list is empty.
        const infrastructure::SystemClock clock;
        application::StationList stations( clock, settings.max_stations );
        const std::unique_ptr<application::IStationRuntime> runtime = make_station_runtime( settings, program_folder );
        infrastructure::SystemRandom random;
        // The stopper is made first: the start hands it the program of a
        // station whose stop came while the program was starting.
        application::StationStopper stopper( stations, *runtime, log_stopped_station );
        application::StationStarter starter(
            stations,
            profiles,
            *runtime,
            random,
            [&stopper]( const std::string& station_id )
            {
                stopper.stop_program( station_id );
            } );

        http::Server server(
            build_router(
                page_folder, settings.admin_token, profiles, stations, starter, stopper, languages, mcp_tools ),
            server_name() );
        http::StationConnections connections = build_station_connections( stations );
        connections.most_stations = settings.max_stations;
        server.serve_station_connections( std::move( connections ) );
        if ( !server.bind( http::listen_address, settings.port ) )
        {
            write_log(
                LogLevel::error,
                "cannot listen on " + address_text( settings.port ) +
                    ": another program holds the port, or the system does not allow it; set " +
                    std::string( port_variable ) + " to a free port" );
            return exit_runtime_error;
        }

        // On a stop signal the stations are stopped first, while the server
        // still serves their connections: each connection is closed with
        // code 1000, which asks the program of the station to end, and a
        // program that has not ended within 10 s is ended by force. Then
        // the server is asked to stop; listen below returns on this
        // thread. The signal is caught only once the port is taken, and is
        // let go before the server ends.
        const infrastructure::StopSignal stop_signal(
            [&server, &stopper]()
            {
                write_log( LogLevel::info, "stopping: every station is stopped first" );
                stop_every_station( stopper );
                server.stop();
            } );

        // The timeouts are applied on a thread of their own, apart from
        // the threads of the connections; the changes are written to the
        // log after the list has let its mutex go.
        const infrastructure::PeriodicTask timeouts(
            timeout_check_period,
            [&stations]()
            {
                for ( const application::StateChange& change : stations.check_timeouts() )
                {
                    infrastructure::log_state_change( change );
                }
            } );

        write_log( LogLevel::info, "listening on " + address_text( server.port() ) );
        const bool listened = server.listen();
        // A station started while the others were stopped, or every
        // station when the server failed, is stopped here. Its connection
        // is closed already, so its program is ended by force after 10 s.
        stop_every_station( stopper );
        if ( !listened )
        {
            write_log(
                LogLevel::error, "the server on " + address_text( server.port() ) + " failed to wait for connections" );
            return exit_runtime_error;
        }

        write_log( LogLevel::info, "stopped; the port " + std::to_string( server.port() ) + " is closed" );

        return exit_success;
    }
}  // namespace ev_charging::composition
