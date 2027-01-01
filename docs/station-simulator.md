# Station Simulator

> **Status:** the station profiles are built: the files, their rules, the
> reading at startup and `GET /v1/station-profiles`. The side of the
> service of the connection is built too: the check of the id, the token
> and the subprotocol, the answers to `BootNotification`,
> `StatusNotification` and `Heartbeat`, the log of every message, and the
> timeouts below. The station program `ev-charging-station` is built for OCPP
> 1.6J: its settings, the connection, `BootNotification`,
> `StatusNotification`, `Heartbeat`, connecting again, and the stop
> ("Running a Station by Hand" below). The service starts it with
> `POST /v1/stations`, as a process on Windows and as a container on
> Linux; the container is not yet checked on a Linux host. Stopping a
> station by request, charging sessions, faults and OCPP 2.0.1 are
> design, no code yet.

## What a Station Is

A station is the program `ev-charging-station`: a local process on Windows, a
container of the image `ev-charging-station` on Linux. It behaves like
a real charger: it connects to the service, reports that it is alive, reports
its state and runs charging sessions with a simulated flow of energy.

One process or one container is one station. What kind of station it is —
AC or DC, which connectors, how much power — is set by its profile; each
connector charges one car at a time.

## Settings of a Station

The service passes the settings as environment variables when it starts the
process or the container, so the program is the same in both cases:

| Variable | Example | Meaning |
|---|---|---|
| `EVC_STATION_ID` | `st-7f3a` | Id given by the service |
| `EVC_SERVICE_URL` | `ws://ev-charging-service:8080/stations/st-7f3a/connection` | Where to connect |
| `EVC_STATION_TOKEN` | — | Secret of this station, sent when it connects |
| `EVC_STATION_PROFILE` | `{"schema_version": 1, "id": "ac-22-type2", ...}` | The whole profile as JSON, so the station reads no files |

Every variable is required and may not be empty. The id is 1 to 32
characters of `a`-`z`, `0`-`9` and `-`; the address starts with `ws://`.
The profile has the format of a profile file ("Station Profiles" below),
`schema_version` `1` included, and at most 32 767 characters, the limit
of an environment variable on Windows, counted the same on every system;
for now its `protocol` must be `ocpp1.6`. A missing or wrong variable
stops the program with code 2 before it connects, and the message names
the variable and never shows the token:

```text
2026-12-20T10:20:30Z ERROR EVC_STATION_ID is not set; the station needs the id the service gave it
2026-12-20T10:20:30Z ERROR EVC_STATION_PROFILE: connectors[0].max_power_kw: 0 is not above zero
```

The station takes the heartbeat interval from the service, not from a
setting: the reply to `BootNotification` holds it, `10` seconds, as a
central system tells a real charger. When the reply gives `0`, the
station takes 10 seconds itself.

## Connection

The station opens one WebSocket connection to
`/stations/{id}/connection` of the service:

- The subprotocol of the connection is the `protocol` of the profile:
  `ocpp1.6` or `ocpp2.0.1`.
- The station signs in with HTTP Basic in the request that opens the
  connection: the user name is its id (`EVC_STATION_ID`), the password its
  token (`EVC_STATION_TOKEN`). This is security profile 1 of OCPP 1.6J. A
  wrong id or token is refused; [security.md](security.md) lists the
  controls.
- A second connection with the same station id replaces the first one: the
  service closes the old connection and keeps the new one.
- A connection that does not open, is refused or is lost is made again
  every 5 seconds, and every new connection starts with
  `BootNotification` again, as a real charger does after a break of its
  network.

## Messages

The station speaks **OCPP 1.6J** or **OCPP 2.0.1**, as its profile says, over
its WebSocket connection; the subprotocol tells the service which one.
OCPP 1.6J, the most common protocol of real chargers, is built first; the
table below is its subset, so a station talks to the service as a real
charger would. A profile of OCPP 2.0.1 is listed with the other profiles,
but a station with it is not started until OCPP 2.0.1 is built:
`POST /v1/stations` with such a profile answers 400 `invalid_request`. The
service accepts only the stations it started itself; connecting a real
charger is not designed.

| Message | Direction | When |
|---|---|---|
| `BootNotification` | station → service | Right after the connection opens |
| `Heartbeat` | station → service | Every `interval` seconds of the reply to `BootNotification` |
| `StatusNotification` | station → service | A connector changes state; `connectorId` 0 is the whole station |
| `StartTransaction` | station → service | A charging session begins |
| `MeterValues` | station → service | Every few seconds during charging |
| `StopTransaction` | station → service | A charging session ends |
| `RemoteStartTransaction` | service → station | A driver starts charging from the page |
| `RemoteStopTransaction` | service → station | A driver or operator finishes charging |

Example of a heartbeat in OCPP 1.6J form: `[2, "19223201", "Heartbeat", {}]`
— message type 2 (call), a unique message id, the action, the payload.

What the station program sends now:

- `BootNotification` with `chargePointVendor` `EV Charging Lab`,
  `chargePointModel` the id of the profile and `firmwareVersion` the
  version of the product. An id of the profile longer than the 20
  characters of `chargePointModel` stops the program with code 2.
- On `Accepted`: `StatusNotification` `Available` with `NoError` for
  every connector of the profile, then `Heartbeat` every `interval`
  seconds. On `Pending` or `Rejected`: `BootNotification` again after
  `interval` seconds.
- A `CALL` of the service gets `CALLERROR` `NotImplemented`: the station
  takes no message of the service yet.

Every frame, in both directions, is a line of the output of the station,
in the form of the log of the service; the token never is:

```text
2026-12-20T10:20:30Z INFO st-7f3a -> service: [2,"1","BootNotification",{"chargePointModel":"ac-22-type2","chargePointVendor":"EV Charging Lab","firmwareVersion":"0.5.0"}]
2026-12-20T10:20:30Z INFO service -> st-7f3a: [3,"1",{"currentTime":"2026-12-20T10:20:30Z","interval":10,"status":"Accepted"}]
```

The state of a connector in the service follows its last
`StatusNotification`: `Available` makes it `available`, `Faulted` makes it
`faulted`. Every message, in both directions, is a line in the log of the
service.

### OCPP 2.0.1

OCPP 2.0.1 keeps the same frame (`[2, id, action, payload]`) but names and
groups some messages differently. The same subset in OCPP 2.0.1:

| OCPP 1.6J | OCPP 2.0.1 |
|---|---|
| `BootNotification` | `BootNotification` |
| `Heartbeat` | `Heartbeat` |
| `StatusNotification` | `StatusNotification` |
| `StartTransaction` | `TransactionEvent` with `eventType` `Started` |
| `MeterValues` during a session | `TransactionEvent` with `eventType` `Updated` |
| `StopTransaction` | `TransactionEvent` with `eventType` `Ended` |
| `RemoteStartTransaction` | `RequestStartTransaction` |
| `RemoteStopTransaction` | `RequestStopTransaction` |

The service reads both versions into the same events of a station (booted,
heartbeat, connector state, session started, meter value, session ended),
so the station logic, the page and the MCP tools do not depend on the
version.

## Station Profiles

A profile describes one type of station. Profiles are JSON files in
`station/profiles/`, one file `<id>.json` for each; the build copies them
to the folder `profiles` next to the program. The service reads them at
startup and lists them at `GET /v1/station-profiles`
([api.md](api.md)). A new type of station is a new file, without a
change of code.

| Field | Rule |
|---|---|
| `schema_version` | Version of the profile format: `1`; see [versioning.md](versioning.md) |
| `id` | Short name, 1 to 32 characters of `a`-`z`, `0`-`9` and `-`, the same as the name of the file without `.json`: `ac-22-type2`, `dc-150-ccs2` |
| `title` | Name shown on the page: UTF-8 text in any language, 1 to 100 characters |
| `current` | `ac` or `dc` |
| `max_station_power_kw` | Power of the whole station in kW, above zero and not always whole (`7.4`), shared by the connectors that charge at the same time |
| `protocol` | The OCPP version, as the name of the WebSocket subprotocol: `ocpp1.6` (OCPP 1.6J) or `ocpp2.0.1` |
| `connectors` | List of one or more connectors, each with `id`, `type` and `max_power_kw`; the ids are `1`, `2`, `3` ... in their order, without gaps |
| `connectors[].type` | `type2`, `ccs2` or `chademo` |
| `connectors[].max_power_kw` | Power of the connector in kW, above zero |

A file is UTF-8 without a byte order mark. A field the service does not
know is ignored, so a new optional field keeps `schema_version` `1`.
Every file must pass: a file that is not UTF-8 or not JSON, an unknown
`schema_version`, a missing field, a field of another type, a broken rule,
an id that is not the name of the file and an id that two files have all
stop the service at startup with code 2, before anything starts.
`--check-config` reads the profiles the same way and prints their ids;
the message names the file and the field:

```text
2026-12-20T10:20:30Z ERROR station profile <folder>/profiles/ac-7-type2.json: connectors[0].max_power_kw: 0 is not above zero
```

Connector types: `type2` (AC), `ccs2` (DC), `chademo` (DC); `gbt` (DC)
comes later.
The current of a connector comes from its type, and `current` of the
profile is the current of the station's main connectors: `dc-50-multi` is a
DC station that also has an AC connector of Type 2.

Built-in profiles:

| Id | Current | Connectors | Station power | Protocol | Typical place |
|---|---|---|---|---|---|
| `ac-7-type2` | AC | 1 × Type 2, 7.4 kW | 7.4 kW | `ocpp1.6` | Home or workplace wallbox |
| `ac-22-type2` | AC | 2 × Type 2, 22 kW | 44 kW | `ocpp1.6` | Street or parking charger |
| `dc-50-multi` | DC | CCS2 50 kW, CHAdeMO 50 kW, Type 2 43 kW | 50 kW | `ocpp1.6` | Older fast charger |
| `dc-150-ccs2` | DC | 2 × CCS2, 150 kW | 150 kW shared | `ocpp2.0.1` | Fast charger at a road |
| `dc-350-hpc` | DC | 2 × CCS2, 350 kW | 700 kW | `ocpp2.0.1` | High-power charger at a highway |

### Power sharing

When several connectors charge at the same time and their sum is above
`max_station_power_kw`, the station divides the power equally between them.
When one session ends, the others get the freed power.

## Simulated Charging

- **AC:** the power is the lowest of the connector limit and the on-board
  charger of the simulated car (7.4, 11 or 22 kW); it stays flat until the
  battery is full.
- **DC:** the power rises to the connector limit in the first minute, holds,
  and falls when the simulated battery is above 80 %.
- Energy grows by power × time; it is sent in `MeterValues` in Wh.
- A session ends on a stop request or when the simulated battery is full.

## Faults

For tests, a station can be told to fail: lose the connection, stop the
heartbeats, report a connector error. The service must show each case on the
page with the right state.

## Timeouts

| What | Value | Result |
|---|---|---|
| No accepted `BootNotification` after the start | 30 s | State `failed` |
| No message of any kind from the station | 3 × `interval`: 30 s with the interval of 10 s | State `offline` |
| Stop of a station | 10 s | The process is ended through its handle, the container is killed by `stop -t 10` |

A closed connection alone does not make a station `offline`: the station
may connect again at once. Only the silence of 3 × `interval` does.

The station program has timeouts of its own:

| What | Value | Result |
|---|---|---|
| The connection did not open, was refused or was lost | 5 s | The station connects again and sends `BootNotification` again |
| The service closed the connection with code 1000 | none | The station ends with code 0: the service stops it |
| No answer to a message of the station | 30 s | The connection is taken as lost |

## Running a Station by Hand

The build makes the program next to the service, in the build folder:
`station/Release/ev-charging-station.exe` on Windows (Visual Studio puts the
configuration in the path), `station/ev-charging-station` on Linux. In
PowerShell, from the repository root:

```powershell
cmake --build --preset windows-vs2019-release --target ev-charging-station
.\out\build\windows-vs2019-release\station\Release\ev-charging-station.exe --version   # ev-charging-station 0.5.0

$env:EVC_STATION_ID = "st-7f3a"
$env:EVC_SERVICE_URL = "ws://localhost:8080/stations/st-7f3a/connection"
$env:EVC_STATION_TOKEN = "<token of the station>"
$env:EVC_STATION_PROFILE = Get-Content -Raw -Encoding UTF8 station\profiles\ac-22-type2.json
.\out\build\windows-vs2019-release\station\Release\ev-charging-station.exe
```

The service accepts only the stations it knows, with their tokens: those
it started itself on `POST /v1/stations`, which gives each its id and its
token in these variables. A station started by hand against a running
service is refused with 401 and tries again every 5 seconds. The test `ctest --preset
windows-vs2019-release -R station` runs the program against a server of
the service with a station in its list.

Ctrl+C, Ctrl+Break or the closing of its console window stops the station
on Windows, SIGINT or SIGTERM on Linux: it closes its connection, writes
`stopped` and exits with code 0. The service stops a station it started
by closing its connection with code 1000 (normal closure): the station
writes that the service stopped it and exits with code 0 as well; every
other close of the connection is a break after which it connects again. `ev-charging-station --help` lists the
settings and the exit codes.
