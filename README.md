# EV Charging Lab

A simulator of a network of electric-vehicle charging stations, built around
a C++ service that starts, stops and follows the stations, and a web page that
shows them.

> **Status:** version 0.5.0, the MCP endpoint, is built: the service
> with its settings and `--check-config`, `GET /health`, the station
> profiles, the administrator token, `POST /v1/stations`, which starts a
> station as a process on Windows or a container on Linux, the station
> program, which connects over OCPP 1.6J and sends heartbeats,
> `GET /v1/stations`, and `DELETE /v1/stations/{id}`, which stops a
> station. The page at `/ui/` has its administrator screen, which
> starts, lists and stops stations and shows them on a map, where a
> click picks the point of a new station. The page follows the stations
> without a reload, and its operator screen lists them with a filter for
> problems and shows the event log of a station,
> `GET /v1/stations/{id}/events`, and its driver map shows which
> stations have a free connector. The page is in English and Ukrainian:
> its language switch lists the languages the administrator allows with
> `PUT /v1/languages`, from the section "Languages" of the administrator
> screen. `POST /mcp` speaks MCP with the administrator token and offers
> the read tools `list_station_profiles`, `list_stations` and
> `get_station` and the tools `start_station` and `stop_station`, which
> call their routes of `/v1/`, so a station can be started and stopped
> from a conversation. The charging sessions and the roles are not
> built yet; the container runtime is not yet checked on a Linux host.
> What is built is in [docs/roadmap.md](docs/roadmap.md), "Current
> Baseline". The rest of this file describes the service as it is
> planned, and each section is corrected when its part is built.

This repository has four connected parts:

1. **The central service** (`src/`) accepts requests on port `8080`, starts and
   stops stations, keeps the current state of every station and serves the
   web page.
2. **The station simulator** (`station/`) is the program of one station: a
   local process on Windows, a container on Linux. It connects to the service over WebSocket, sends
   heartbeats, reports its state and simulates charging sessions: power,
   energy, faults, lost connections. Stations are of different types — AC and
   DC, Type 2, CCS2 and CHAdeMO connectors, from a 7 kW wallbox to a 350 kW
   high-power charger — and each type is a profile file in
   `station/profiles/`.
3. **The web page** (`frontend/`) lists the stations, starts and stops them and
   shows the state of each one without reloading.
4. **The MCP endpoint** (`POST /mcp`) offers the same operations to AI clients
   such as Claude Code: list, read, start and stop stations.

## Where the Service Runs

| Where | How it starts |
| --- | --- |
| Windows development | Built with Visual Studio 2019, run from the build folder; every station runs as a local process `ev-charging-station.exe` |
| Linux host | Built with GCC and CMake; every station runs as a container through `docker` or `podman`. The code does not depend on one distribution |

Everything the project puts on a Linux host lives in one folder,
`~/ev-charging`, and every container, image and network carries the label
`ev-charging=1`, so the whole project is removed in one step
([deploy/README.md](deploy/README.md)).

## How the Service Is Put Together

Six modules and a thin `main`. An arrow means "uses": a module may only reach
the modules its arrows point to, and never back.

```text
┌─────────────────────────────────────────────────┐
│                     main                        │
│    starts the process and returns exit code     │
└──────────────────────┬──────────────────────────┘
                       ▼
┌─────────────────────────────────────────────────┐
│                  composition                    │
│  reads settings, picks adapters, wires routes   │
└──────────┬────────────────────────────┬─────────┘
           ▼                            ▼
┌──────────────────────┐    ┌──────────────────────┐
│         http         │    │    infrastructure    │
│   port 8080, HTTP    │    │    station runtime,  │
│   request parsing    │    │  station connections,│
│   and reply format   │    │       storage        │
└──────────┬───────────┘    └──────────┬───────────┘
           └────────────┬──────────────┘
                        ▼
        ┌─────────────────────────────────────┐
        │             application             │
        │   start, stop and list stations,    │
        │       follow charging sessions      │
        └────────────────┬────────────────────┘
                         ▼
        ┌─────────────────────────────────────┐
        │               domain                │
        │  station, session, states, rules    │
        └─────────────────────────────────────┘
```

The sixth module, `ocpp`, stands beside `application` above `domain`: it
reads and writes the OCPP messages of the stations and turns them into the
events of a station, and only `infrastructure` and `composition` use it.
The module `text` holds UTF-8 text at the boundaries of the system (UTF-16
on Windows, environment variables, the console, the log) and uses no other
module; the service and the station program `ev-charging-station` share it.

`domain` sits at the bottom on purpose. It knows nothing about HTTP,
containers, the network or the clock, which is what lets the station rules be
tested without starting a server. Stations are started only from
`infrastructure`, through one of two station runtimes that `composition`
picks from `EVC_STATION_RUNTIME`:

| Runtime | Where | How a station runs |
| --- | --- | --- |
| `process` | Windows development, the default there | `ev-charging-station.exe` as a child process of the service |
| `container` | Linux host, the default there | The image `ev-charging-station` through `docker` or `podman` |

The station program and its settings are the same in both runtimes, so a
station is written and debugged as a process on Windows and then checked in a
container on Linux. Details are in "Station Runtimes" of
[docs/architecture.md](docs/architecture.md).

The MCP endpoint is one more route group of `composition`. Each MCP tool runs
through the same router as the matching HTTP route, so the page and an AI
client pass the same checks and reach the same use cases.

## Stations

```text
  start requested
        │
        ▼
  ┌──────────┐  no heartbeat in 30 s   ┌────────┐
  │ starting │ ──────────────────────► │ failed │
  └────┬─────┘                         └────────┘
       │ first heartbeat
       ▼
  ┌───────────┐  session started       ┌──────────┐
  │ available │ ─────────────────────► │ charging │
  │           │ ◄───────────────────── │          │
  └────┬──────┘  session finished      └──────────┘
       │ stop requested
       ▼
  ┌──────────┐
  │ stopping │ ──► container removed
  └──────────┘
```

A station can also become `faulted` (it reports an error) or `offline` (its
heartbeats stopped). The full lifecycle, the messages a station sends and the
timeouts are in [docs/architecture.md](docs/architecture.md) and
[docs/station-simulator.md](docs/station-simulator.md).

## HTTP Service

```text
src/        C++ service: domain, application, http, infrastructure, composition
station/    station simulator, runs in every station container
frontend/   web page served at /ui/, ES modules without frameworks
docker/     Dockerfiles of the service and the station
mcp/        MCP tool descriptions
api/        OpenAPI contract of the HTTP API
tests/      CTest suite and its data
cmake/      CMake helpers and third-party wrappers
ci/         build scripts for Linux and Windows
deploy/     deployment to a Linux host
tools/      helper scripts, the mechanical checks, the git hooks in tools/git-hooks/
docs/       architecture, API, security, build and run
specs/      one specification folder per feature
```

Endpoints. Built: `GET /health`; `GET /ui/`, with the top bar with the
version, the switch of the role, the switch of the language and the
token field, the developer console, the administrator screen, which
starts a station, lists the stations, stops them, shows them on a map
and sets the languages, the operator screen and the driver map, all of
which follow the stations without a reload; `GET` and
`PUT /v1/languages`; `GET /v1/station-profiles`; `GET` and
`POST /v1/stations`; `GET` and `DELETE /v1/stations/{id}`;
`GET /v1/stations/{id}/events`; and the station connection
`/stations/{id}/connection` with the boot notification, the heartbeats
and the status of the connectors; and `POST /mcp` with its five tools.
Planned: the charging sessions and their routes, the meter values and
the roles.

| Method | Path | Purpose |
| --- | --- | --- |
| `GET` | `/health` | Confirm that the service process responds; the station runtime is not checked |
| `GET` | `/v1/languages` | The languages that have a translation file, those users may pick and the default one |
| `PUT` | `/v1/languages` | Set the languages users may pick and the default language |
| `GET` | `/v1/station-profiles` | List the types of stations that can be started: AC or DC, connectors, power |
| `GET` | `/v1/stations` | List the stations with their profile, state, last heartbeat and every connector with its state and session |
| `GET` | `/v1/stations/{id}` | Read one station with its connectors and sessions |
| `GET` | `/v1/stations/{id}/events` | Read the event log of one station: its last 200 events, newest first |
| `POST` | `/v1/stations` | Start a new station with a name, a profile and a place on the map; answers 202 with state `starting` |
| `DELETE` | `/v1/stations/{id}` | Finish an active session, stop the station process or container and remove the station |
| `POST` | `/v1/stations/{id}/sessions` | Start charging on a free connector |
| `DELETE` | `/v1/stations/{id}/sessions/{session_id}` | Finish one charging session |
| `WebSocket` | `/stations/{id}/connection` | The channel of one station: boot notification, heartbeats, status, meter values |
| `POST` | `/mcp` | Model Context Protocol endpoint for AI clients: `list_station_profiles`, `list_stations`, `get_station`, `start_station`, `stop_station`; needs the administrator token |
| `GET` | `/ui/` | The web page: the screens of the administrator, the operator and the driver, which follow the state of every station without reloading |

The routes of `/v1/` and `/mcp` are to check the role of the caller; for
now every `/v1/` path checks the administrator token. Request and response bodies, the
error format and the error codes are in [docs/api.md](docs/api.md); roles and
security controls are in [docs/security.md](docs/security.md).

## Build and Run

The C++17 service lives in `src/`. Both platforms follow the same three
steps; only the shell and the preset name differ.

```text
   Windows / Visual Studio 2019     Linux / GCC
   ────────────────────────────     ───────────

   1. cmake --preset                1. cmake --preset
      windows-vs2019-release           linux-release
   2. cmake --build --preset        2. cmake --build --preset
   3. ctest --preset                3. ctest --preset
      run the .exe                     run the binary
```

### On Windows — Visual Studio 2019

In PowerShell from the repository root:

```powershell
cmake --preset windows-vs2019-release
cmake --build --preset windows-vs2019-release
ctest --preset windows-vs2019-release
.\out\build\windows-vs2019-release\src\Release\ev-charging-service.exe --version
```

The last line prints the first line of the log and then
`ev-charging-service 0.5.0`, the version from the root `CMakeLists.txt`.

The project is developed and checked with Visual Studio 2019. GitHub
Actions builds it with Visual Studio 2022 (preset
`windows-vs2022-release`), so the code must build without warnings on
both.

### On Linux

```bash
cmake --preset linux-release
cmake --build --preset linux-release
ctest --preset linux-release
out/build/linux-release/src/ev-charging-service
```

### Station image (Linux)

```bash
docker build -f docker/station.Dockerfile -t ev-charging-station:dev .
```

On a host with Podman the same command works through its `docker` emulation,
or with `podman build`.

### Smoke check

```bash
curl -s http://localhost:8080/health
curl -s -o /dev/null -w '%{http_code}\n' http://localhost:8080/ui/
```

Expected: `{"status":"ok","version":"0.5.0"}` and `200`. More checks are in
[docs/build-and-run.md](docs/build-and-run.md).

## Runtime Dependencies and Environment

Third-party libraries are pinned to exact versions. The libraries of the
program reach the code only through wrapper targets in `cmake/`; the
library of the page is served by the service with the page. A copy of each
library lives in the repository, unchanged, so neither the build nor the
page downloads one:

| Library | Version | Purpose | Copy in |
| --- | --- | --- | --- |
| cpp-httplib | 0.72.0 | HTTP server, and the WebSocket server and client of the station connections | `third_party/cpp-httplib/` |
| nlohmann-json | 3.12.0 | JSON parsing and serialization | `third_party/nlohmann-json/` |
| GoogleTest | 1.18.0 | Unit tests, run through CTest | `third_party/googletest/` |
| Leaflet | 1.9.4 | The map of the page, served by the service with the page | `frontend/vendor/leaflet/` |

The service reads these environment variables at startup:

| Variable | What it does | Default |
| --- | --- | --- |
| `EVC_PORT` | Port of the service: API, page, MCP, station connections; a whole number from 1 to 65535 | `8080` |
| `EVC_ADMIN_TOKEN` | Token of the administrator for every `/v1/` path and for `POST /mcp`; required | unset |
| `EVC_MAX_STATIONS` | The most stations at the same time, a whole number from 1 to 1000; one more is refused with 429. The server has a thread for the connection of each station, on top of those for the other requests | `20` |
| `EVC_STATION_RUNTIME` | `process` (Windows only) or `container` | `process` on Windows, `container` elsewhere |
| `EVC_STATION_EXECUTABLE` | Path to `ev-charging-station.exe`, which must exist; required for `process` | unset |
| `EVC_CONTAINER_COMMAND` | Container tool for `container`, split on spaces: `docker`, `podman`, `sudo -n podman` | `podman` |
| `EVC_STATION_IMAGE` | Image of the station containers for `container`, never pulled | `ev-charging-station:dev` |

The variables below are planned and come with the features that use them:

| Variable | What it does | Default |
| --- | --- | --- |
| `EVC_STATION_PORT` | Port where stations connect over WebSocket | same as `EVC_PORT` |

## Before the First Commit After a Clone

Install the git hook. It stops a commit with a secret, then runs the
mechanical checks of the staged files (encoding, forbidden words, links,
white space):

```bash
cp tools/git-hooks/pre-commit.sh .git/hooks/pre-commit
```

The same checks of the whole repository: `sh tools/check.sh`.

## Where to Look Next

| You want to | Read |
| --- | --- |
| Understand components, lifecycle and request paths | [docs/architecture.md](docs/architecture.md) |
| See the JSON shape of every request and response | [docs/api.md](docs/api.md) |
| Work on the station container | [docs/station-simulator.md](docs/station-simulator.md) |
| Work on the C++ code | [src/README.md](src/README.md) |
| Check roles and security controls | [docs/security.md](docs/security.md) |
| Build and run the service | [docs/build-and-run.md](docs/build-and-run.md) |
| Install the service on a Linux host or remove it | [deploy/README.md](deploy/README.md) |
| See what is built and what comes next | [docs/roadmap.md](docs/roadmap.md) |
| Start a new feature | the phase and its task ([docs/tasks/](docs/tasks/plan.md)); the behaviour of the product is described in [docs/](docs/README.md). Specifications ([specs/README.md](specs/README.md)) are kept for a later trial and are not used now |
| Follow the code, comment and commit rules | [docs/CODING_STYLE.md](docs/CODING_STYLE.md) |
| Give instructions to coding assistants | [AGENTS.md](AGENTS.md) |
| Go through the steps before a commit | [docs/change-checklist.md](docs/change-checklist.md) |
