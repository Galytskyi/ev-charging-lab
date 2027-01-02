# Changelog

What each version of EV Charging Lab adds, changes and fixes. The version
follows Semantic Versioning and is written only in the root
`CMakeLists.txt`; work that is not in a version yet is listed under
"Unreleased".

## Unreleased

### Added

- The workflow "Package" of GitHub Actions builds the Linux programs in
  Rocky Linux 8 (glibc 2.28, GCC 13), tests them, builds the station image
  and keeps all of it, with the folders the service needs, as one
  artifact for 7 days.
- A pushed tag `v<version>` publishes that package as a release of the
  repository; a tag with a hyphen is a trial build, and only the last 5
  trial builds are kept. "Run workflow" publishes a release too, with the
  tag it is given or `v<version>`.

### Changed

- The base of the station image is now Rocky Linux 8 minimal instead of
  Debian 12 slim, the system the package is built on.

- The station program `ev-station-sim` is now `ev-charging-station`, and
  its image `ev-charging-station:dev`, so its name goes with
  `ev-charging-service`.

## 0.5.0

The MCP endpoint: an AI client such as Claude Code lists, starts and
stops the stations from a conversation through `POST /mcp`, with the
administrator token and the same checks as the page. On Linux the
stations still run as containers not yet checked on a Linux host.

### Added

- The MCP endpoint `POST /mcp`, with the administrator token: one
  JSON-RPC 2.0 message in each request and one JSON reply, no stream
  and no session. It speaks MCP 2025-11-25 and takes 2025-06-18, but
  not 2025-03-26, which asks a server to accept a batch of messages;
  `initialize` gives the tools capability and `serverInfo` with the
  name `ev-charging-lab` and the version of the product, `ping` an
  empty result, `tools/list` the tools of the service, `tools/call`
  calls one, and a notification gets 202 without a body. JSON-RPC
  errors (`-32700`, `-32600`, `-32601`, `-32602`, `-32603`) come with
  HTTP 200. `GET /mcp` is 405, a request with the header `Origin` is
  403 `origin_not_allowed`, and a header `MCP-Protocol-Version` with
  another version is 400 `invalid_request`.
- The read tools of the MCP endpoint: `list_station_profiles`,
  `list_stations` and `get_station`. Each is described by a JSON file of
  `mcp/` (name, title, description, input schema, route), which the
  build copies next to the program and the service reads at its start;
  `--check-config` prints their names, and a broken file stops the
  service with code 2. A tool sends the request of its route through the
  same router as the page, with the token of the request to `/mcp`, and
  gives the body of the reply as text and as `structuredContent`; an
  error of the API is a tool error with `isError: true`, and an `id` that
  is not of its pattern a tool error `invalid_request`.
- The tools that start and stop a station: `start_station` sends
  `name`, `profile` and `location` as the body of `POST /v1/stations`,
  and `stop_station` sends `DELETE /v1/stations/{id}`, so the checks of
  the page hold for them in the same order, and an error such as
  `station_name_taken`, `station_limit_reached` or `station_busy` is a
  tool error with its `code` and `message`. Both answer at once, with
  the state `starting` or `stopping`, and do not wait for the station.
  After a success the result has a second text, the note of the tool
  file (`success_note`), which says to follow the station with
  `get_station` or `list_stations`.
- `.mcp.json` connects Claude Code started in the repository to the MCP
  endpoint as the server `ev-charging`, with the token from the variable
  `EVC_ADMIN_TOKEN` of its environment; `mcp/README.md` says how to
  connect and check it.

## 0.4.0

The station state: the page follows the stations without a reload, on
the screens of the administrator, the operator and the driver, in
English and Ukrainian, and the operator reads the event log of a
station. On Linux the stations still run as containers not yet checked
on a Linux host.

### Added

- The event log of a station: `GET /v1/stations/{id}/events` gives the
  last 200 events of the station, newest first, each with its time in
  UTC, its kind, its connector and the states before and after: the
  start, every `BootNotification`, every change of the state of the
  station or of a connector, a lost heartbeat, a boot timeout and a
  stop. The log is kept in memory and goes with the station.
- The languages of the page: `GET /v1/languages` gives the languages
  that have a translation file (`available`), those users may pick
  (`allowed`) and the default one, and `PUT /v1/languages` sets the last
  two, with 400 `invalid_request` that names the field for a setting that
  breaks a rule. The service reads `ui/locales/*.json` at startup; a file
  whose name is not an ISO 639-1 code, that is not UTF-8 JSON or that has
  another `schema_version` is skipped with a line in the log. The setting
  is kept in memory: after a start users may pick `en` and `uk`, and the
  default is `en`.
- The page at `/ui/` follows the stations by itself: it asks
  `GET /v1/stations` every 2 seconds, counted from the previous answer,
  waits while its tab is in the background, and draws again only the
  rows and cells that changed. A band at the top of the page says when
  the service does not answer. In the developer console the requests of
  the poll share one row with their count.
- The operator screen of the page: a switch in the top bar picks the
  screen of the administrator, the operator or the driver, as a view of
  the page only. The operator sees the table of all stations with a
  filter for those offline, failed or with a connector faulted, and the
  card of a station with its connectors and its event log, which follows
  the station without a reload; only the open card asks for its log.
- The driver map of the page: every station is a mark by what it means
  for a driver, a free connector, all busy or faulted, or no connection,
  told by its shape and symbol as well as its colour. The marks follow
  the stations, and the map keeps its place and zoom. A mark, or the
  list under the map, opens the card of a station with the title of its
  profile, its address and each connector with its type, power and
  state. On a phone the page is one column and the card stays at the
  bottom.
- The page in Ukrainian: `frontend/locales/uk.json` holds every text of
  the page. The language switch in the top bar lists only the languages
  the administrator allows, each by its own name, and keeps the choice
  of a user in the browser; a language taken away falls back to the
  default one, and the errors of the service show in the chosen
  language. The section "Languages" ends the administrator screen: it
  lists every language that has a file, with a box for those users may
  pick and the choice of the default, and saves them with
  `PUT /v1/languages`.
- `tools/check.sh` finds a key of `frontend/locales/en.json` that another
  translation file lacks, so a new text cannot be left out of a
  language.

### Removed

- The button "Refresh" of the table of stations: the table follows the
  stations without it.

## 0.3.0

Station control: an administrator starts a station with its place on
the map, sees the stations in a table and on a map, and stops them,
from the page at `/ui/` or through the API. On Windows each station is
a process; on Linux a container, not yet checked on a Linux host.

### Changed

- `POST /v1/stations` needs `location` now, with `latitude` and
  `longitude`: a body of `0.2.0` with only `name` and `profile` answers
  400 `invalid_request`, "The field location is required.". Before
  `1.0.0` such a change stays in `/v1/`; a client adds the place of the
  station to its body.

### Added

- A map on the administrator screen, drawn by Leaflet 1.9.4 from its
  copy in `frontend/vendor/leaflet/` with the tiles of OpenStreetMap: a
  click on it, or a drag of its pin, fills the latitude and the
  longitude of the form "Start a station", and every station is a mark
  with its name and state, drawn again with the table.
- The administrator screen of the page at `/ui/`: the form "Start a
  station", with the name, the profile from the titles of
  `GET /v1/station-profiles`, the latitude, the longitude and the
  address, and the table of stations with their state, connectors, last
  heartbeat and place, a button "Refresh" and a button "Stop" in each
  row, after a confirmation. An error shows the text of its code from
  `frontend/locales/en.json`, and a 401 leads to the field of the token.
- The frame of the page at `/ui/`: a top bar with the name and the
  version of the service, the field of the administrator token, kept in
  the `sessionStorage` of the tab, and a developer menu. Its console
  lists every request of the page in Traffic, with the bodies and a
  `curl` command that holds `$EVC_ADMIN_TOKEN` in place of the token, and
  the health and version of the service in Servers. The texts come by
  key from `frontend/locales/en.json`.
- `POST /v1/stations` takes the place of a station on the map, `location`
  with `latitude`, `longitude` and an optional `address` of up to 200
  characters, and checks every field: a wrong one answers 400
  `invalid_request` with a message that names the field and its rule, and
  a body that is not valid UTF-8 is refused before it is read as JSON.
  `GET /v1/stations` and `GET /v1/stations/{id}` show the place.
- `EVC_MAX_STATIONS`, 20 by default, limits the number of stations; one
  more answers 429 `station_limit_reached`. `--check-config` checks and
  prints it.
- `DELETE /v1/stations/{id}` stops a station: 202 with the state
  `stopping` at once, 404 `station_not_found` for an unknown id, 409
  `station_busy` while it is stopping. The service closes the connection
  of the station with code 1000, the program ends by itself or is ended
  by force after 10 s (a container gets `stop -t 10` and `rm`), and the
  station leaves the list and frees its place under the limit. On Ctrl+C,
  Ctrl+Break or SIGTERM the service stops every station this way before
  it closes its port.
- The station program ends with code 0 when the service closes its
  connection with code 1000; after any other close it connects again, as
  before.

## 0.2.0

One station: the service starts a station on request, the station
connects by itself over OCPP 1.6J, boots and sends heartbeats, and is
seen in the list of stations. On Windows each station is a process; on
Linux a container, not yet checked on a Linux host.

### Added

- Station profiles: the files `station/profiles/*.json` of
  `"schema_version": 1` for `ac-7-type2`, `ac-22-type2`, `dc-50-multi`,
  `dc-150-ccs2` and `dc-350-hpc`, copied to the folder `profiles` next to
  the program. The service reads and checks them at startup and with
  `--check-config`; a broken profile stops it with code 2 and a message
  that names the file and the field.
- `GET /v1/station-profiles` lists the profiles.
- The OCPP library `ocpp`: the frames CALL, CALLRESULT and CALLERROR, and
  the messages BootNotification, Heartbeat and StatusNotification of
  OCPP 1.6J, read into the events of a station and written from them; a
  broken frame gets the CALLERROR code of OCPP 1.6J. Only a CALL is
  answered: a broken CALLRESULT or CALLERROR of a station is logged and
  dropped. A time is read in
  any zone with its offset, `Z`, `+02:00` or `-05:00`, and with a
  fraction of a second, and kept in UTC; the service writes every time in
  whole seconds with `Z`.
- The station connection, WebSocket `/stations/{id}/connection` with the
  subprotocol `ocpp1.6` and HTTP Basic with the id and the token of the
  station; a wrong token is 401, another subprotocol 400, and a second
  connection replaces the first. A path whose id is not 1 to 32
  characters of `a`-`z`, `0`-`9` and `-` is no station connection and
  answers 404, before anything is logged. The service answers
  `BootNotification` (Accepted, interval 10 s), `StatusNotification` and
  `Heartbeat`, and writes every frame to its log.
- The states of a station, `starting`, `online`, `offline` and `failed`,
  with the timeouts: no boot within 30 s is `failed`, 3 × 10 s without a
  message `offline`.
- `GET /v1/stations` and `GET /v1/stations/{id}`; an unknown id is 404
  `station_not_found`.
- The station program `ev-charging-station` (`station/`): it reads
  `EVC_STATION_ID`, `EVC_SERVICE_URL`, `EVC_STATION_TOKEN` and
  `EVC_STATION_PROFILE`, the whole profile as JSON of
  `"schema_version": 1`, at most 32 767 characters; a missing or wrong one
  stops it with code 2 and a message that names it. It connects with
  `ocpp1.6` and HTTP Basic, sends `BootNotification`, `StatusNotification`
  `Available` for each connector and `Heartbeat` every interval, connects
  again every 5 s when the connection is lost, writes every frame to its
  output and exits with code 0 on Ctrl+C, Ctrl+Break or SIGTERM. On
  Linux it ignores SIGPIPE, so a connection the service closed is lost
  and made again, and does not end the program. `--version` prints
  `ev-charging-station 0.2.0`.
- The setting `EVC_ADMIN_TOKEN`, required: every path under `/v1/` needs
  `Authorization: Bearer <token>` and answers 401 `unauthorized` without
  it. `--check-config` prints the token as `<hidden>`.
- `POST /v1/stations` with `name` and `profile` (`ac-22-type2` when not
  given) answers 202 `starting` at once and starts the station program;
  400 `invalid_request` for a wrong body or name and for a profile of
  OCPP 2.0.1, 404 `profile_not_found`, 409 `station_name_taken`, 503
  `station_runtime_unavailable`. Each station gets an id `st-xxxx` and a
  token of 32 random bytes.
- The process runtime of Windows: each station is a process of
  `EVC_STATION_EXECUTABLE` with its settings in its environment, its
  output in `logs/stations/<id>.log` next to the service, in a job object
  that ends it with the service.
- The settings `EVC_STATION_RUNTIME` (`process` on Windows, `container`
  elsewhere) and `EVC_STATION_EXECUTABLE`, printed by `--check-config`.
- The container runtime of Linux: each station is a container `evc-<id>`
  of `EVC_STATION_IMAGE` (`ev-charging-station:dev`), started through
  `EVC_CONTAINER_COMMAND` (`podman`) with the label `ev-charging=1`, in
  the network `evc-stations`, with 64 MB of memory and half a processor;
  `--add-host host.containers.internal:host-gateway` lets the station
  reach the service by the same name under podman and docker;
  its settings and token are in the environment of the command, never in
  its arguments. Tested on Windows against a fake container command; not
  yet checked on a Linux host.
- `docker/station.Dockerfile`: the image of the station program alone on
  Debian 12 slim, run by a user without the rights of root.
- One function starts every program of the service with a list of
  arguments, never through a shell.
- A request body above 64 KiB is not read: every method and path answers
  413 `request_too_large` before a token is checked or a route found.

### Changed

- `--check-config` and the start of the service fail with code 2 when
  `EVC_ADMIN_TOKEN` is not set.
- On Windows `--check-config` and the start of the service fail with code
  2 when `EVC_STATION_EXECUTABLE` is not set or names no file.

## 0.1.0

The service skeleton: the program starts, reads its settings, answers
`GET /health` and serves an empty page at `/ui/`. No station runs yet.

### Added

- The CMake project of `ev-charging-service`, with the presets
  `windows-vs2019-release` (Visual Studio 2019) and `linux-release` (GCC
  and Ninja). The build downloads nothing: cpp-httplib 0.72.0,
  nlohmann-json 3.12.0 and GoogleTest 1.18.0 are kept in `third_party/`.
  The tests run with `ctest`.
- The five modules of the service, `domain`, `application`, `http`,
  `infrastructure` and `composition`, with `main` on top; each depends
  only on the modules below it.
- The version of the product, `0.1.0`, from the root `CMakeLists.txt`; the
  build stops when it is missing.
- The command line: `--check-config` reads and prints the settings and
  exits with 0, or with 2 on a settings error; `--version` and `--help`.
- The setting `EVC_PORT`, the port of the service, `8080` by default.
- The HTTP server: `GET /health` answers
  `{"status":"ok","version":"0.1.0"}`; an unknown route or method gets a
  JSON error (`route_not_found`, `method_not_allowed`); every answer
  carries the header `Server: EVChargingLab/0.1.0`.
- An empty page at `/ui/` that names the service and shows its version;
  `/ui` is sent to `/ui/`. The page files are read only inside the folder
  `ui` next to the program.
- The stop on Ctrl+C and Ctrl+Break on Windows, on SIGINT and SIGTERM on
  Linux.
- The log: one line of UTF-8 text on the standard output for each event.
- UTF-8 text inside the program; the command line, environment
  variables, paths and the console are converted from and to UTF-16 at
  the Windows boundary.
- `tools/check.sh`, the mechanical checks of the files: encoding,
  forbidden words, links, white space.
- The git hook `tools/git-hooks/pre-commit.sh`, which stops a commit
  with a secret and runs the mechanical checks of the staged files.
- The skills build and run for the coding assistant, and
  `tools/service-start.sh` and `tools/service-stop.sh`, which start the
  service on Windows, check `GET /health` and stop it.
