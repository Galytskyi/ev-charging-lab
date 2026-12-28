#pragma once

// The service as a whole: the HTTP server with the routes of the service,
// on the port of the settings, until a person or the system asks it to
// stop.
//
//   run_service( settings, station profiles )
//       |
//       | the languages of the page: the translation files in
//       | ui/locales next to the program, a broken one skipped with a
//       | line in the log
//       | the station runtime of the settings: processes of the station
//       | program, their output in logs/stations next to the program
//       | build_router: every route of the service, with the page files
//       | from the folder ui next to the program, the administrator token
//       | for /v1/, the station profiles, the list of stations, the
//       | use cases that start and stop a station, the languages and
//       | the MCP tools
//       | build_station_connections: the WebSocket connections of the
//       | stations, answered with OCPP 1.6J
//       v
//   http::Server --> takes EVC_PORT on 0.0.0.0 --> answers requests
//   infrastructure::PeriodicTask --> every second: the timeouts of the
//                                    stations, the changes to the log
//       ^
//       | stop every station, then stop()
//   infrastructure::StopSignal <-- Ctrl+C, Ctrl+Break, SIGTERM
//
// Before the server stops, every station the service started is stopped
// as DELETE /v1/stations/{id} stops it: its connection is closed with
// code 1000, its program ends by itself or by force after 10 s, and it
// leaves the list.
//

#include "application/language_settings.h"
#include "application/start_station.h"
#include "application/station_list.h"
#include "application/stop_station.h"
#include "composition/settings.h"
#include "domain/station_profile.h"
#include "http/mcp_tools.h"
#include "http/router.h"
#include "http/station_connections.h"

#include <filesystem>
#include <string>
#include <vector>

namespace ev_charging::composition
{
    // The value of the header Server in every reply: the name of the
    // product and its version, "EVChargingLab/0.1.0".
    //
    std::string server_name();

    // The name of the folder of the page files, next to the program, where
    // the build copies them.
    //
    constexpr const char* page_folder_name = "ui";

    // The name of the folder of the translation files of the page, inside
    // the folder of the page files: ui/locales/en.json.
    //
    constexpr const char* locales_folder_name = "locales";

    // The prefix of the versioned routes of the API. Every request under
    // it needs the administrator token, also one to a path no route has.
    //
    constexpr const char* api_prefix = "/v1/";

    // The router with every route of the service:
    //
    //   GET /health   the service is alive, and its version
    //   GET /ui       301 to /ui/
    //   GET /ui/...   the files of page_folder: /ui/ is its index.html,
    //                 /ui/app.js its app.js; nothing outside it is read
    //   /v1/...       only with "Authorization: Bearer <admin_token>",
    //                 401 unauthorized otherwise:
    //
    //     GET /v1/languages          the available languages, the ones
    //                                users may pick and the default one
    //     PUT /v1/languages          a new setting of the languages: 200
    //                                and the languages, or 400
    //                                invalid_request with the field
    //     GET /v1/station-profiles   the profiles, in the order given
    //     GET /v1/stations           every station of the list
    //     POST /v1/stations          starts a station through the use
    //                                case: 202 at once, "starting"; the
    //                                failure of a runtime goes to the log
    //     GET /v1/stations/{id}      one station; 404 station_not_found
    //                                when the list has no such id
    //     DELETE /v1/stations/{id}   stops the station through the use
    //                                case: 202 at once, "stopping"; 404
    //                                station_not_found, 409 station_busy
    //                                when it is stopping already
    //
    //   POST /mcp     the MCP endpoint, with the same token as /v1/ and
    //                 no header Origin, with the tools given; a tool calls
    //                 its route of /v1/ through this router
    //                 (add_mcp_routes)
    //
    // The list of stations, the use cases and the languages must outlive
    // the router.
    //
    http::Router build_router(
        const std::filesystem::path& page_folder,
        const std::string& admin_token,
        std::vector<domain::StationProfile> profiles,
        const application::StationList& stations,
        application::StationStarter& starter,
        application::StationStopper& stopper,
        application::LanguageSettings& languages,
        std::vector<http::McpTool> mcp_tools = {} );

    // The station connections of the service: the subprotocol ocpp1.6 of
    // OCPP 1.6J, the tokens of the stations of the list, the answers of
    // the service to their frames, and the log of the service for the
    // lines about the connections. The list must outlive them.
    //
    http::StationConnections build_station_connections( application::StationList& stations );

    // Runs the service with settings, station profiles and MCP tools that
    // are already checked. It writes
    // "listening on 0.0.0.0:<port>" to the log when it answers requests,
    // serves until a stop signal comes, and then writes a line that it
    // stopped and closed the port.
    //
    // The stations run in the runtime of the settings: as processes of
    // settings.station_executable, or as containers of
    // settings.station_image through settings.container_command; the
    // output of a station process, or of the container command for a
    // station, goes to the folder logs/stations next to the program.
    //
    // Returns exit_success after a stop, and exit_runtime_error, with an
    // ERROR line in the log, when the port cannot be taken or the server
    // fails.
    //
    int run_service(
        const Settings& settings,
        const std::vector<domain::StationProfile>& profiles,
        const std::vector<http::McpTool>& mcp_tools );
}  // namespace ev_charging::composition
