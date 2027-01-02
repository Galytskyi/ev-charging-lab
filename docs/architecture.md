# EV Charging Lab Architecture

> **Status:** the six modules and `main` exist with the dependencies of
> the table "Modules"; `composition` reads the settings and answers
> `--check-config`, `http` serves `GET /health` and the page files at
> `/ui/`, and `domain` holds the version of the product, the station
> profiles, the events of a station and the states of a station with
> their timeouts. The station connections are built on the side of the
> service: `http` accepts the WebSocket connection of a station, `ocpp`
> reads its frames of OCPP 1.6J, `infrastructure` answers them, and the
> list of stations of `application` keeps the state, which
> `GET /v1/stations` shows ("Station Connection" below). The station
> program `ev-charging-station` connects, boots, reports its connectors and
> sends heartbeats; it uses the modules `domain`, `ocpp` and `text`
> (UTF-8 text at the boundaries, shared with the service).
> `POST /v1/stations` starts a station through the use case of
> `application` and the process runtime of `infrastructure`, which runs
> `ev-charging-station.exe` on Windows, or the container runtime, which runs
> the image of the station through podman or docker on Linux ("Station
> Runtimes" below); the container runtime is tested on Windows against a
> fake container command and is yet to be checked on a Linux host. The
> place of a station and the limit of stations are built with the start.
> `DELETE /v1/stations/{id}` stops a station through the use case of
> `application` in the background, and the service stops every station
> the same way when it exits ("Stop a station" below); the stop of a
> container is tested against the fake container command only. The
> storage and the other request paths of the stations below are design,
> no code yet.

## Purpose

The service simulates a network of charging stations for electric vehicles.
Every station is a separate program that behaves like a real charger: it
connects to the central service, reports its state and runs charging
sessions. On Windows a station runs as a local process, on Linux as a
container. The central service starts and stops stations, keeps their current
state and shows it on web pages. An AI client reaches the same operations
through an MCP endpoint.

## Components

```text
  ┌─────────────────────┐     ┌─────────────────────┐
  │       Browser       │     │     MCP client      │
  │ pages served at /ui │     │ such as Claude Code │
  └─────────────────────┘     └─────────────────────┘
             │ JSON over HTTP            │ POST /mcp, JSON-RPC
┌────────────┼───────────────────────────┼─────────────────────────────────────────────────────────┐
│            ▼                           ▼        ev-charging-service — one process, port 8080     │
│   ┌───────────────────────────────────────────┐             ┌──────┐                             │
│   │                   http                    │             │ main │                             │
│   └───────────────────────────────────────────┘             └──────┘                             │
│      ▲            │                         ▲                  │                                 │
│      │            │                         │                  ▼                                 │
│      │            │                         │          ┌────────────────┐                        │
│      │            │                         └──────────│  composition   │                        │
│      │            │                                    └────────────────┘                        │
│      │            │                                       │    │                                 │
│      │            │     ┌─────────────────────────────────┘    │                                 │
│      │            ▼     ▼                                      ▼                                 │
│      │  ┌─────────────────────┐                        ┌────────────────┐                        │
│      │  │     application     │◀───────────────────────│ infrastructure │╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌┐        │
│      │  └─────────────────────┘                        └────────────────┘               ╎        │
│      │            │                                            │     │                  ╎        │
│      │            │                                            │     │ start, stop      ╎ later  │
│      │            ▼                                            ▼     │                  ╎        │
│      │  ┌─────────────────────┐                            ┌──────┐  │                  ╎        │
│      │  │       domain        │◀───────────────────────────│ ocpp │  │                  ╎        │
│      │  └─────────────────────┘                            └──────┘  │                  ╎        │
│      │                                                               │                  ╎        │
└──────┼───────────────────────────────────────────────────────────────┼──────────────────┼────────┘
       │                                                               │                  ╎
       │ WebSocket: heartbeat, status, sessions                        │                  ╎
       │                                                               ▼                  ▼
  ┌─────────────────────┐                                     ┌──────────────────┐  ┌────────────┐
  │      Stations       │◀────────────────────────────────────│ Station runtime  │  │ PostgreSQL │
  │ ev-charging-station │                                     │ process: Windows │  │   later    │
  └─────────────────────┘                                     │ container: Linux │  └────────────┘
                                                              └──────────────────┘

main            starts the process, returns the exit code
composition     reads settings, picks adapters, wires the route groups
http            server, router, request parsing, reply and error bodies
infrastructure  station runtime, station connections, storage
application     use cases: start, stop, list stations, follow sessions
domain          station, session, states and rules
ocpp            OCPP frames and messages, read into station events
```

### Modules

| Module | Responsibility | Depends on |
|---|---|---|
| `domain` | Station profile, station, connector, charging session, their states, the rules of state changes and of power sharing | Standard library only |
| `application` | Use cases: start a station, stop it, list stations, follow sessions; the list of stations in memory, the clock port `IClock` and the `IStationRuntime` port | `domain` |
| `ocpp` | The OCPP protocol of the stations: the frames CALL, CALLRESULT and CALLERROR, the messages of OCPP 1.6J with the rules of their fields, and the interface `IOcppProtocol`, which reads the messages of a station into the events of `domain` (booted, heartbeat, connector state) and writes them back, so OCPP 2.0.1 can be added behind the same interface | `domain`, the JSON library |
| `http` | HTTP server, router, request parsing, reply and error bodies; the WebSocket connections of the stations and the check of the request that opens one | `application` |
| `infrastructure` | The two station runtimes, the answers to the messages of the stations, the clock of the system, storage | `application`, `ocpp` |
| `composition` | Reads the settings, picks the station runtime, wires the routes; the only module that knows all others | All |
| `text` | UTF-8 text at the boundaries of the system: the conversion to and from UTF-16 on Windows, environment variables, the console in UTF-8, the log; shared with the station program `ev-charging-station` | Standard library and the Windows API only |

Dependencies go one way. `domain` never knows about HTTP, processes,
containers or a database, so its rules are tested without any of them.

The MCP endpoint is one more route group of `composition`, not a module of its
own. Each MCP tool turns into the same request a browser sends, so the page
and an AI client pass the same checks and reach the same use cases.

## Station Runtimes

`application` starts and stops a station only through the port
`IStationRuntime`. `infrastructure` has two implementations of it, and
`composition` picks one from the settings at startup:

```text
                   application
                        │
                        │ IStationRuntime: start( station ), stop( station )
                        ▼
        ┌───────────────┴────────────────┐
        ▼                                ▼
 ProcessStationRuntime          ContainerStationRuntime
 Windows development            Linux host
 runs ev-charging-station.exe        runs the image ev-charging-station
 as a child process             through docker or podman
```

| Variable | What it does | Default |
|---|---|---|
| `EVC_STATION_RUNTIME` | `process` runs every station as a local process, Windows only; `container` as a container | `process` on Windows, `container` elsewhere |
| `EVC_STATION_EXECUTABLE` | Path to `ev-charging-station.exe`, which must exist; required when the runtime is `process` | unset |
| `EVC_CONTAINER_COMMAND` | The container tool; split on spaces, so `docker` or `sudo -n podman` are valid values; read for `container` | `podman` |
| `EVC_STATION_IMAGE` | Image of the station containers, never pulled; a name that does not start with `-`; read for `container` | `ev-charging-station:dev` |

Rules both runtimes follow:

- A station gets its settings (`EVC_STATION_ID`, `EVC_SERVICE_URL`,
  `EVC_STATION_TOKEN` and the others of
  [station-simulator.md](station-simulator.md)) as environment variables, so
  the station program is the same in both runtimes.
- Arguments are passed as a list of values, never as a command line through a
  shell, so nothing a client sends can become shell syntax. Both runtimes
  start their programs with one function, `start_command`
  (`src/infrastructure/command.h`): `CreateProcessW` on Windows, with each
  argument quoted the way the C runtime of the program splits it again, and
  `posix_spawnp` on Linux. The program gets only the environment it is
  given, and its output and errors go to one file.
- A misspelled runtime or a missing executable is a settings error:
  `--check-config` names the variable and exits with code 2.
- The station logic, the page and the MCP tools do not depend on the runtime.

The station program is written and debugged as a process on Windows first;
the container runtime is then checked on a Linux host.

### The process runtime

`ProcessStationRuntime` (`src/infrastructure/process_station_runtime.h`)
starts `EVC_STATION_EXECUTABLE` with `CreateProcessW`:

- The program gets no argument; the settings of the station are its
  environment, a sorted UTF-16 block with
  `EVC_STATION_ID`, `EVC_SERVICE_URL`
  (`ws://127.0.0.1:<EVC_PORT>/stations/<id>/connection`),
  `EVC_STATION_TOKEN`, `EVC_STATION_PROFILE` (the profile as the JSON of a
  profile file) and `SystemRoot`, `PATH`, `TEMP` and `TMP` of the service.
  No other variable of the service reaches the station.
- The process has no console. Its standard output and its errors go to
  `logs/stations/<id>.log` in the folder of the service program; it
  inherits that file and no other handle of the service.
- It starts suspended and is put in a job object that ends its processes
  when the service ends, in any way, before it runs.
- The runtime keeps the handle of each process. A console program on
  Windows has no soft stop signal such as SIGTERM, and a station process
  has no console for Ctrl+Break, so the service asks a station to end by
  closing its WebSocket connection with code 1000; the program then exits
  with code 0 by itself. `stop` waits up to 10 s for that, and only then
  ends the process through its handle, never by its name or process id.
  The log of the service says which of the two it was.

A start that fails (the program cannot be started, the log file cannot be
made) answers 503 `station_runtime_unavailable`; the station leaves the
list, and the reason is an `ERROR` line in the log of the service.

### The container runtime

`ContainerStationRuntime` (`src/infrastructure/container_station_runtime.h`)
runs the words of `EVC_CONTAINER_COMMAND` with the arguments after them:

```text
first start:  network inspect --format {{.Name}} evc-stations
              network create --label ev-charging=1 evc-stations   when it is not there
each start:   run -d --pull never --name evc-<id> --label ev-charging=1
                  --network evc-stations
                  --add-host host.containers.internal:host-gateway
                  --memory 64m --cpus 0.5
                  -e EVC_STATION_ID -e EVC_SERVICE_URL
                  -e EVC_STATION_TOKEN -e EVC_STATION_PROFILE <EVC_STATION_IMAGE>
stop:         stop -t 10 evc-<id>, then rm evc-<id>
```

- Every argument comes from the settings or from the id the service made;
  neither the name of the station nor anything else of the request becomes
  an argument, so nothing a client sends can become an option of the
  container. The container is named by the id, not by the name.
- `-e NAME` without a value makes the command take the value from its own
  environment: the values, the token of the station among them, are only in
  the environment of the command, never in its arguments, which every user
  of the host can read. The command gets the variables of the service it
  needs (`HOME`, `XDG_RUNTIME_DIR`, `DOCKER_HOST` and the like), but no
  `EVC_` variable, so the administrator token does not reach it.
- `EVC_SERVICE_URL` is
  `ws://host.containers.internal:<EVC_PORT>/stations/<id>/connection`.
  Podman gives every container that name for its host, docker does not, so
  `--add-host host.containers.internal:host-gateway` names it in every
  run, for the address of the host, and the same URL works with both.
  Whether the Podman of the host takes `host-gateway`, and whether the
  station reaches the service that way, is checked on the Linux host.
- `--pull never`: the image is built on the host and never fetched from a
  registry, so a missing image is an error, not a download.
- The output and errors of the command go to `logs/stations/<id>.log` next
  to the service; the station writes its own log in the container
  (`podman logs evc-<id>`).
- A `run` that fails answers 503 `station_runtime_unavailable`, as with a
  process; the runtime removes a container it may have made (`rm -f`), so
  the name is free again. `stop` sends SIGTERM through `stop -t 10`, on
  which the station closes its connection and exits; the command kills a
  container still there after 10 s. When the service stops, it stops and
  removes the containers of its stations; the network stays.

The image is `docker/station.Dockerfile`: the station program alone on
Rocky Linux 8 minimal, run by a user without the rights of root
([docker/README.md](../docker/README.md)).

### Start and forget

The service starts a station and does not wait for it, as with a real
charger: a central system never runs a charger, it only accepts its
connection.

```text
 "start station-01"
    ContainerStationRuntime:  podman run -d --name evc-st-7f3a ...; the command returns at once
    ProcessStationRuntime:    CreateProcess ev-charging-station.exe, keep the handle
    ← the answer comes at once; no thread waits for the station

 "stop station-01"
    ContainerStationRuntime:  podman stop evc-st-7f3a, then podman rm
    ProcessStationRuntime:    end the process through its handle

 is the station alive?
    only from the station itself: boot notification, heartbeats, status
    over its WebSocket connection; no boot notification accepted within
    30 s → failed; no message within 3 × the heartbeat interval → offline
```

Two things are separate on purpose:

- **The protocol** behaves as in real life: the station opens the connection
  itself, reports itself and receives commands over the same connection.
- **Starting and stopping a container or a process** only imitates that a
  station was installed or removed; it is not part of the protocol.

## Station Lifecycle

```text
   [*]
    │ start requested
    ▼
┌──────────┐  no boot notification accepted within 30 s                       ┌────────┐
│ starting │─────────────────────────────────────────────────────────────────▶│ failed │
└──────────┘                                                                  └────────┘
    │ boot accepted, status Available                                             │
    ▼                                                                             │
┌───────────┐                              ┌──────────┐                           │
│           │  station reports an error    │          │                           │
│           │─────────────────────────────▶│ faulted  │                           │
│           │  error cleared               │          │───────────────────────┐   │
│           │◀─────────────────────────────│          │                       │   │
│           │                              └──────────┘                       │   │
│           │                                   ▲ station reports an error    │   │
│           │                                   │                             │   │
│           │                              ┌──────────┐                       │   │
│           │  session started             │          │                       │   │
│ available │─────────────────────────────▶│ charging │                       │   │
│           │  session finished            │          │                       │   │
│           │◀─────────────────────────────│          │                       │   │
│           │                              └──────────┘                       │   │
│           │                                   │ no message for 3 × interval │   │
│           │                                   ▼                             │   │
│           │                              ┌──────────┐                       │   │
│           │  no message for 3 × interval │          │                       │   │
│           │─────────────────────────────▶│ offline  │                       │   │
│           │  a message again             │          │                       │   │
│           │◀─────────────────────────────│          │                       │   │
└───────────┘                              └──────────┘                       │   │
    │                                           │                             │   │
    │ stop requested             stop requested │              stop requested │   │ stop requested
    ▼                                           ▼                             ▼   ▼
┌──────────────────────────────────────────────────────────────────────────────────────┐
│                                       stopping                                       │
└──────────────────────────────────────────────────────────────────────────────────────┘
    │ station stopped
    ▼
   [*]
```

- The diagram shows one connector. A station with several connectors has the
  station state (`starting`, `online`, `offline`, `failed`, `stopping`) and a
  state of each connector (`available`, `charging`, `faulted`); see "Station
  Profiles" in [station-simulator.md](station-simulator.md).
- `starting`, `stopping` and `offline` are set by the service; a station never
  reports them.
- `offline` means the process or container may still run, but no message
  of any kind came from the station within 3 × the heartbeat interval; the
  interval is 10 s, given in the reply to the boot notification. A closed
  connection alone does not make a station `offline`, since the station may
  connect again at once.
- A stop request during `charging` first finishes the session, then stops the
  station.

## Station Connection

What is built of the lifecycle: the states of the station itself, which
its messages and its silence set.

```text
   [*]
    │ the station is put in the list
    ▼
┌──────────┐  no boot accepted within 30 s   ┌────────┐
│ starting │────────────────────────────────▶│        │──┐
└──────────┘                                 │ failed │  │ a boot is Rejected
    │ boot accepted                          │        │◀─┘
    ▼                                        └────────┘
┌────────┐                              ┌─────────┐
│        │   no message for 3 × 10 s    │         │
│ online │─────────────────────────────▶│ offline │
│        │   a message again            │         │
│        │◀─────────────────────────────│         │
└────────┘                              └─────────┘
```

```text
┌─────────┐                  ┌──────────────┐             ┌─────────────────┐       ┌─────────────┐
│ Station │                  │ http::Server │             │ StationMessages │       │ StationList │
└────┬────┘                  └──────┬───────┘             └────────┬────────┘       └──────┬──────┘
     │                              │                              │                       │
     │ WebSocket upgrade, ocpp1.6,  │                              │                       │
     │ Basic st-7f3a:token          │                              │                       │
     │─────────────────────────────▶│                              │                       │
     │                              │                              │                       │
     │                              │ token_of(st-7f3a)            │                       │
     │                              │─────────────────────────────────────────────────────▶│
     │                              │                              │                       │
     │ 101, Sec-WebSocket-Protocol: │                              │                       │
     │ ocpp1.6                      │                              │                       │
     │◀╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌│                              │                       │
     │                              │                              │                       │
     │ [2,"1","BootNotification",   │                              │                       │
     │ {...}]                       │                              │                       │
     │─────────────────────────────▶│                              │                       │
     │                              │                              │                       │
     │                              │ answer(st-7f3a, frame)       │                       │
     │                              │─────────────────────────────▶│                       │
     │                              │                              │                       │
     │                              │                              │ apply(StationBooted)  │
     │                              │                              │──────────────────────▶│
     │                              │                              │                       │
     │                              │                              │ online, boot accepted │
     │                              │                              │◀╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌│
     │                              │                              │                       │
     │                              │ [3,"1",{"status":"Accepted", │                       │
     │                              │ ...,"interval":10}]          │                       │
     │                              │◀╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌│                       │
     │                              │                              │                       │
     │ the answer                   │                              │                       │
     │◀╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌│                              │                       │
     │                              │                              │                       │
     │                              │                              │              ┌────────┴───────┐
     │                              │                              │              │ PeriodicTask,  │
     │                              │                              │              │ every second:  │
     │                              │                              │              │ check_timeouts │
     │                              │                              │              └────────────────┘
```

- `http::Server` checks the request that opens the connection before it
  switches protocols and keeps one open connection for each station; a
  second connection of a station replaces the first.
- `StationMessages` reads each frame with `IOcppProtocol` of OCPP 1.6J,
  applies the event to the list and writes the answer. Every frame, in
  both directions, and every change of a state is a line of the log.
- `StationList` is shared by the threads of the connections, the thread
  of the timeouts and the threads of the API. One mutex guards it, and
  under it the list only reads and changes its records; the log and the
  network are written after the mutex is free.
- The clock is the port `IClock` of `application`; the tests give their
  own clock, so the timeouts of 30 s are tested without waiting.

## Request Paths

### Start a station

```text
┌─────────┐                   ┌─────────┐               ┌─────────────────┐   ┌─────────┐
│ Browser │                   │ Service │               │ Station runtime │   │ Station │
└────┬────┘                   └────┬────┘               └────────┬────────┘   └────┬────┘
     │                             │                             │                 │
     │ POST /v1/stations           │                             │                 │
     │ {"name": "station-01",      │                             │                 │
     │  "profile": "ac-22-type2",  │                             │                 │
     │  "location": {...}}         │                             │                 │
     │────────────────────────────▶│                             │                 │
     │                             │                             │                 │
     │                             │──┐ check the fields and     │                 │
     │                             │  │ the limit of stations,   │                 │
     │                             │  │ give an id and a token,  │                 │
     │                             │◀─┘ state "starting"         │                 │
     │                             │                             │                 │
     │                             │ start ev-charging-station with   │                 │
     │                             │ the station settings and    │                 │
     │                             │ the profile                 │                 │
     │                             │────────────────────────────▶│                 │
     │                             │                             │                 │
     │                             │ the program is started      │                 │
     │                             │◀╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌│                 │
     │                             │                             │                 │
     │ 202 Accepted,               │                             │                 │
     │ state "starting"            │                             │                 │
     │◀╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌│                             │                 │
     │                             │                             │                 │
     │                             │ WebSocket connect,          │                 │
     │                             │ BootNotification            │                 │
     │                             │◀──────────────────────────────────────────────│
     │                             │                             │                 │
     │                             │ BootNotification accepted,  │                 │
     │                             │ heartbeat interval          │                 │
     │                             │╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌▶│
     │                             │                             │                 │
     │                             │ StatusNotification          │                 │
     │                             │ Available                   │                 │
     │                             │◀──────────────────────────────────────────────│
     │                             │                             │                 │
     │                             │──┐ state "available"        │                 │
     │                             │  │                          │                 │
     │                             │◀─┘                          │                 │
     │                             │                             │                 │
     │ GET /v1/stations            │                             │                 │
     │────────────────────────────▶│                             │                 │
     │                             │                             │                 │
     │ station-01,                 │                             │                 │
     │ state "available"           │                             │                 │
     │◀╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌╌│                             │                 │
```

### Stop a station

```text
Browser
  → DELETE /v1/stations/st-7f3a
  → state "stopping"; the token of the station is no longer accepted
  → 202 {"id":"st-7f3a","name":"station-01","state":"stopping"}, at once
  → within a second the server closes the WebSocket of the station, code 1000
  → the thread of the stops, one station after another:
      process:    the program ends by itself ── at most 10 s ──► ended through its handle
      container:  stop -t 10 evc-st-7f3a ────────────────────► rm evc-st-7f3a
  → the station leaves GET /v1/stations; its place under EVC_MAX_STATIONS is free
```

- The request does not wait for the program: the use case
  `StationStopper` (`src/application/stop_station.h`) makes the station
  `stopping` under the lock of the list and hands its id to a thread of
  its own. One thread is enough: a station that ends by itself takes about
  a second, and only one that does not keeps the thread for 10 s.
- A second `DELETE` while the station is `stopping` is 409
  `station_busy`; an unknown id is 404 `station_not_found`.
- A `DELETE` that comes while the program of the station is still
  starting may find no program to end. So the start looks at the station
  once the program has started: when it is `stopping` or gone, the start
  hands the program to the same thread, which ends it again, and still
  answers 202 at once, without waiting for the program.
- A `stopping` station has no token: its open connection is closed with
  code 1000, which tells the station program to end rather than connect
  again, and a new connection is refused with 401.
- The station leaves the list also when the runtime fails to end its
  program; the `ERROR` line in the log names what failed, for example the
  container that could not be removed.
- On Ctrl+C, Ctrl+Break or SIGTERM the service stops every station this
  way first, while its server still serves their connections, and only
  then stops the server. A station started meanwhile is stopped after the
  server has stopped; its connection is gone, so its process is ended by
  force after 10 s. The job object of the process runtime ends any
  process that is left when the service ends in any other way.
- Finishing an active charging session before the stop comes with the
  sessions.

### State on the page

The page asks `GET /v1/stations` every 2 seconds, counted from the
answer to the previous request, and waits while its tab is in the
background ([ui.md](ui.md), "Live Refresh"). A push channel (WebSocket or
Server-Sent Events) replaces the polling later, if the polling turns out
to be too slow.

## Deployment

```text
Windows development                      Linux host
  ├── ev-charging-service   port 8080      ├── ev-charging-service   port 8080
  ├── ev-charging-station.exe    station-01     ├── docker or podman
  ├── ev-charging-station.exe    station-02     │     ├── station-01      container
  └── ...                                  │     ├── station-02      container
                                           │     └── ...
                                           └── PostgreSQL            later
```

On Windows the stations connect to the service at `localhost`. On Linux the
stations join a container network of their own and reach the service by its
address in that network, so no station port is published to the host. Every
container, image and network carries the label `ev-charging=1`
([deploy/README.md](../deploy/README.md)).

## Open Decisions

| Decision | Options | Proposal |
|---|---|---|
| Storage | In memory only, or PostgreSQL | In memory for the first version, PostgreSQL when sessions must survive a restart |
| State on the page | Polling, or WebSocket / Server-Sent Events | Polling first |

Decided: stations speak **OCPP 1.6J** or **OCPP 2.0.1** over WebSocket, as the
station profile says; the subprotocol of the connection tells the service
which one. The messages of each version are read behind one interface into
the same station events, so the rest of the service does not depend on the
version. OCPP 1.6J, the most common protocol of real chargers, is built
first, OCPP 2.0.1 next.

Decided: containers are reached through the container command
(`EVC_CONTAINER_COMMAND`), not through the Docker
Engine API; the same command works with Docker and with Podman.
