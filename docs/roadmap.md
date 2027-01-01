# Roadmap

## Current Baseline

Version `0.5.0`: steps 1 to 5 of the first version, the service
skeleton, one station, the station control, the station state and the
MCP endpoint, are built and checked on Windows with Visual Studio 2019. On Linux the container runtime and the station image are
written and tested on Windows against a fake container command, and not
yet checked on a Linux host.

- `ev-charging-service` is built with the CMake presets
  `windows-vs2019-release` and `linux-release` from the copies of its
  libraries in `third_party/`, and its tests run with `ctest`.
- It reads its settings from environment variables, among them
  `EVC_PORT`. `--check-config` prints the settings and exits with 0, or
  with 2 on a settings error; `--version` and `--help` print and exit.
- It listens on port `8080` or `EVC_PORT`. `GET /health` answers
  `{"status":"ok","version":"0.5.0"}`; `/ui/` serves the page, below;
  an unknown route or method gets a JSON error; every answer carries the
  header `Server: EVChargingLab/0.5.0`. A request body above 64 KiB is refused
  with 413 before it is read.
- Ctrl+C or Ctrl+Break on Windows, SIGINT or SIGTERM on Linux stop it.
- Text is UTF-8 inside the program; the command line, environment
  variables, paths and the console are converted from and to UTF-16 at the
  Windows boundary.
- Tools: `tools/check.sh` checks the encoding, forbidden words, links and
  white space; the pre-commit hook stops a secret; the skills build and run build the service, start it,
  check it and stop it.
- The station profiles: the five files of `station/profiles/`, copied
  next to the program by the build, read and checked at startup and by
  `--check-config`, and listed by `GET /v1/station-profiles`.
- The administrator token `EVC_ADMIN_TOKEN`: required, never shown, and
  checked on every path under `/v1/`, with 401 `unauthorized` without it.
- The station connection on the side of the service: WebSocket
  `/stations/{id}/connection` with `ocpp1.6` and the token of the station,
  the answers to `BootNotification`, `StatusNotification` and `Heartbeat`,
  the states `starting`, `online`, `offline`, `failed` with their
  timeouts, and `GET /v1/stations` and `GET /v1/stations/{id}`.
- The station program `ev-charging-station` for OCPP 1.6J: its settings from
  environment variables, the connection with its token, `BootNotification`,
  `StatusNotification` for each connector, `Heartbeat` every interval,
  connecting again every 5 s, and the exit with code 0 on a stop. The
  UTF-8 helpers it shares with the service are in the module `text`.
- Starting a station: `POST /v1/stations` with a name and a profile
  answers 202 `starting` at once; on Windows the service starts
  `ev-charging-station.exe` as a process with the settings of the station in
  its environment, its output in `logs/stations/<id>.log`, in a job
  object that ends it with the service. `EVC_STATION_RUNTIME` and
  `EVC_STATION_EXECUTABLE` are read and checked by `--check-config`.
- On Linux the container runtime runs each station as a container of the
  image `docker/station.Dockerfile` through `EVC_CONTAINER_COMMAND`, podman
  or docker; it is tested on Windows against a fake container command and
  not yet checked on a Linux host.

The station control, step 3, came with `0.3.0`: a station is started
with its place on the map, every field of the request is checked, and
`EVC_MAX_STATIONS` limits the number of stations; `GET /v1/stations`
shows the place. `DELETE /v1/stations/{id}` stops a station: it is
`stopping` at once, its program ends by itself or by force after 10 s,
and it leaves the list; the service stops every station the same way
when it exits. The page at `/ui/` has its frame: the top bar with the
version and the token field, texts by key from `locales/en.json`, and the
developer console with Traffic and Servers. Its administrator screen
starts a station from a form, lists the stations in a table and stops
a station from its row. Its map, Leaflet with the tiles of
OpenStreetMap, shows the stations, and a click on it fills the latitude
and the longitude of the form. The stop of a container is not yet
checked on a Linux host.

The station state, step 4, came with `0.4.0`: the table and the map
follow the stations by themselves, asking `GET /v1/stations` every 2
seconds, and a band at the top of the page says when the service does
not answer. A switch in the
top bar picks the screen of a role; the operator screen lists the
stations with a filter for problems and opens the card of a station
with its event log from `GET /v1/stations/{id}/events`; the driver map
shows each station by whether it has a free connector, and its card
gives the connectors with their type, power and state. The texts of
the page are in English and Ukrainian, in `locales/en.json` and
`locales/uk.json`, and `tools/check.sh` finds a key a translation
lacks. The service lists the translation files with `GET /v1/languages`,
and the administrator sets the languages users may pick and the
default one with `PUT /v1/languages`, from the section "Languages" of
the administrator screen; the language switch in the top bar lists
only those languages.

The MCP endpoint, step 5, came with `0.5.0`: `POST /mcp` speaks MCP
2025-11-25 with the administrator token: `initialize`, `ping`,
`tools/list`, `tools/call` and the notifications, with the JSON-RPC
errors. Its read tools `list_station_profiles`,
`list_stations` and `get_station` and its tools `start_station` and
`stop_station` are described by the files of `mcp/`, read at the start,
and send the request of their route through the same router as the
page, so a station started from a conversation keeps the checks of the
page. `.mcp.json` connects Claude Code started in the repository to
the endpoint, with the token from its environment.

Not built yet: the other routes of
`/v1/` and the roles and the other tokens. The Linux build is written but not yet checked on a Linux host.

## First Version

| Step | Result |
|---|---|
| 1. Service skeleton | The C++ service answers `GET /health` and serves an empty page at `/ui/` |
| 2. One station | The `ev-charging-station` image starts, connects and sends heartbeats |
| 3. Station control | Page 1: list of stations, buttons to start and stop a station |
| 4. Station state | Page 2: the state of every station, refreshed without reloading |
| 5. MCP endpoint | `list_stations`, `get_station`, `start_station`, `stop_station` over `POST /mcp` |

## Later

- Roles with sign-in and a user list in PostgreSQL.
- Driver app as a PWA: find a free station, start and finish charging.
- Simulated traffic: cars arrive, plug in, charge and leave.
- Operator assistant that explains faults and suggests actions.
- Price of charging per kWh: the electricity price from the market operator or the distribution tariff, converted with the official exchange rate of the National Bank of Ukraine; each source behind one interface, a fixed price from the settings first.
- Deployment to a Linux host and a CI pipeline.
