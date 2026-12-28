# HTTP API

> **Status:** `GET /health`, the page files at `/ui/`,
> `GET /v1/languages` and `PUT /v1/languages`,
> `GET /v1/station-profiles`, `POST /v1/stations` with `name`, `profile`,
> `location` and the limit `EVC_MAX_STATIONS`, `GET /v1/stations` and
> `GET /v1/stations/{id}` with the location, the event log of a station
> `GET /v1/stations/{id}/events`, `DELETE /v1/stations/{id}`,
> the station connection `/stations/{id}/connection`, the administrator token on every
> `/v1/` path, the transport of the MCP endpoint `POST /mcp` with
> `initialize`, `ping`, `tools/list`, `tools/call`, the notifications, the read
> tools `list_station_profiles`, `list_stations` and `get_station` and
> the tools `start_station` and `stop_station`, the header
> `Server` and the errors of the router
> (`route_not_found`, `method_not_allowed`, `internal_error`), of the
> tokens (`unauthorized`), of the MCP endpoint (`origin_not_allowed` and
> the JSON-RPC errors), of the page (`file_not_found`), of the stations
> (`station_not_found`, `station_name_taken`, `profile_not_found`,
> `station_busy`, `station_limit_reached`, `station_runtime_unavailable`)
> and of the requests (`invalid_request`, `request_too_large`) are built.
> The other routes are design:
> they and their bodies may change until they are built; this document is
> updated in the same change.

## Rules

- JSON in and out, UTF-8, `Content-Type: application/json; charset=utf-8`.
  Text in JSON may hold any character; a body that is not valid UTF-8 is
  refused with 400. Length limits count characters (Unicode code points),
  not bytes, unless a limit says it is in bytes; identifiers such as the
  station `name` are ASCII on purpose ([CODING_STYLE.md](CODING_STYLE.md), Text and
  Encoding).
- Versioned routes start with `/v1/`. `/health`, `/ui` and `/mcp` are not
  versioned. When a new version of a route is needed is written in
  [versioning.md](versioning.md).
- Names in JSON are `snake_case`.
- Times are UTC in ISO 8601 with whole seconds: `"2026-12-20T10:20:30Z"`.
- The server checks every request itself and never trusts the page.
- A route that starts long work answers `202 Accepted` at once; the client
  follows the state with `GET`.
- Every answer carries the header `Server: EVChargingLab/<version>`, for
  example `EVChargingLab/0.5.0`.
- A path is matched exactly: `/health/` and `/Health` are not `/health`.
  The one group of paths is `/ui/`: every path that starts with it is a
  file of the page.
- A path the service does not know answers 404 `route_not_found` with the
  error body of "Errors" below; the message quotes the path, decoded from
  percent-encoding.
- A known path with a method its routes do not take answers 405
  `method_not_allowed`, with the header `Allow`, for example
  `Allow: GET, HEAD`.
- `HEAD` is answered like `GET`, with the headers and without the body.
- A request body is at most 64 KiB (65 536 bytes). A longer one is not
  read: the request answers 413 `request_too_large` before the token is
  checked or a route is found.
- Every request to a path under `/v1/` carries the administrator token,
  the value of `EVC_ADMIN_TOKEN`, in the header
  `Authorization: Bearer <token>`; the word `Bearer` may be in any case.
  Without the header, with another scheme or with another token the
  answer is 401 `unauthorized` with the header `WWW-Authenticate: Bearer`,
  also for a path no route has; with the token such a path answers 404
  `route_not_found`. Until users and roles exist, this one token opens
  every `/v1/` route, whatever role the table below names. The screens of
  the operator and of the driver are views of the page without a sign-in
  of their own: they read with the same token.
- The service sends nothing by itself; a client follows the state by
  asking again. The page asks `GET /v1/stations` every 2 s while its tab
  is visible, pauses while the tab is in the background and asks at once
  when it is visible again. It asks the event log of a station
  (`GET /v1/stations/{id}/events`) only for the station card that is
  open, not for every station at every poll.

## Routes

| Method | Route | What it does | Role |
|---|---|---|---|
| `GET` | `/health` | The service is alive | Anyone |
| `GET` | `/ui` | `301` to `/ui/` | Anyone |
| `GET` | `/ui/` | The web page: `index.html`; `/ui/<file>` is any other file of the page | Anyone |
| `GET` | `/v1/languages` | Languages that exist, languages users may pick, the default language | Anyone; for now the administrator token |
| `PUT` | `/v1/languages` | Set the languages users may pick and the default language | Administrator |
| `GET` | `/v1/station-profiles` | List of station profiles: types of stations that can be started | All roles; for now the administrator token |
| `GET` | `/v1/stations` | List of stations with their state | All roles; for now the administrator token |
| `GET` | `/v1/stations/{id}` | One station with its current session | All roles; for now the administrator token |
| `GET` | `/v1/stations/{id}/events` | The event log of a station: its last 200 events, newest first | All roles; for now the administrator token |
| `POST` | `/v1/stations` | Start a new station | Administrator |
| `DELETE` | `/v1/stations/{id}` | Stop and remove a station | Administrator |
| `POST` | `/v1/stations/{id}/sessions` | Start charging on one connector | Driver |
| `DELETE` | `/v1/stations/{id}/sessions/{session_id}` | Finish one charging session | Driver, operator |
| `POST` | `/mcp` | MCP endpoint, JSON-RPC | Administrator token |
| `WebSocket` | `/stations/{id}/connection` | Channel of a station: a process or a container | Station: HTTP Basic, its id and token |

Roles and how they are checked are in [security.md](security.md).

## Bodies

### `GET /health`

`200 OK`, the headers `Server: EVChargingLab/0.5.0` and
`Content-Type: application/json; charset=utf-8`, and the body, compact as
the service sends it:

```json
{"status":"ok","version":"0.5.0"}
```

`version` is the version of the product. A check that only needs to know
that the service is alive looks at `"status": "ok"`. The route answers as
soon as the service listens; it does not check the stations or the
container tool.

### `GET /ui/` and the page files

`GET /ui/` answers `200 OK` with `index.html` of the page;
`GET /ui/<file>` with that file, for example `/ui/app.js`; a path that
ends with `/` gets the `index.html` of that folder. `GET /ui`, without the
slash, answers `301 Moved Permanently` with `Location: /ui/` and no body.

A file is sent with its bytes as they are, the header
`X-Content-Type-Options: nosniff`, and the `Content-Type` of its
extension, compared without regard to case:

| Extension | `Content-Type` |
|---|---|
| `.html` | `text/html; charset=utf-8` |
| `.js` | `text/javascript; charset=utf-8` |
| `.css` | `text/css; charset=utf-8` |
| `.json` | `application/json; charset=utf-8` |
| `.svg` | `image/svg+xml` |
| `.png` | `image/png` |
| any other | `application/octet-stream` |

A file that is not there answers 404 `file_not_found`, with the path after
`/ui/` in the message: `The page has no file missing.js.` A path that
could leave the folder of the page answers the same 404 without reading
anything: a part `..` or `.`, an empty part (`//`), a part with `\`, `:` or a
control character, also when they come percent-encoded (`%2e%2e`, `%2f`,
`%5c`).

### `GET /v1/languages`

`200 OK` and the languages, shown here with spaces; the service sends the
body compact:

```json
{
  "available": ["en", "uk"],
  "allowed": ["en", "uk"],
  "default": "en"
}
```

- `available` lists the languages that have a translation file, sorted by
  code. The service reads the files once, at startup, from the folder
  `ui/locales` next to its program, where the build copies
  `frontend/locales/`. A file `<code>.json` gives a language when `<code>`
  is a code of ISO 639-1 (two small Latin letters, such as `en`, `uk`,
  `de`), the file is UTF-8 JSON and it holds `"schema_version": 1`. A file
  that breaks one of these is skipped, and the log of the service names
  the file and the reason; the service still starts:
  `ERROR translation file <path>/de.json is skipped: schema_version is 2, not 1`.
  An `INFO` line names the languages found:
  `INFO languages in <path>/locales: en, uk`.
- `allowed` lists the languages users may pick, in the order the
  administrator gave; `default` is the language of a user who has picked
  none. Both are what the administrator set with `PUT`.
- The setting is kept in memory only, and a restart loses it: after a
  start `allowed` is `["en", "uk"]` and `default` is `"en"`, without a
  language that has no file. When English has no file either, `default`
  is the first of `allowed`; when no language has a file, `allowed` is
  empty and `default` is `"en"`, the language the page has of its own.
- Like every `/v1/` route, it needs the administrator token for now;
  without it the answer is 401 `unauthorized`.

### `PUT /v1/languages`

Sets the languages users may pick and the default language:

```json
{
  "allowed": ["en", "uk"],
  "default": "en"
}
```

The service checks the body in this order and answers the first check
that fails, 400 `invalid_request` with the message given; nothing
changes then. Other fields of the body are not read.

| Check | Message |
|---|---|
| The body is valid UTF-8 | `The body is not valid UTF-8.` |
| It is JSON | `The body is not valid JSON in UTF-8.` |
| It is one object | `The body must be a JSON object.` |
| `allowed` is there | `The field allowed is required.` |
| `allowed` is a list of texts | `The field allowed must be a list of language codes in quotes.` |
| `default` is there and is text | `The field default is required.`, `The field default must be a language code in quotes.` |
| `allowed` holds 1 or more codes | `The field allowed must hold at least one language.` |
| Each code of `allowed`, in its order, is one of `available` and is not in `allowed` before it | `The field allowed holds fr, which has no translation file; the available languages are en, uk.`, `The field allowed holds uk more than once.` |
| `default` is one of `allowed` | `The field default must be one of the languages of allowed: en.` |

The codes of `allowed` are taken one by one, and the first wrong code is
named: `{"allowed":["uk","uk","fr"],"default":"uk"}` is refused for the
second `uk`, "The field allowed holds uk more than once.", before `fr`
is reached.

Otherwise `200 OK` and the new languages, the body of
`GET /v1/languages`, and an `INFO` line in the log:
`users may pick the languages uk, en now; the default is uk`. Without
the administrator token the answer is 401 `unauthorized`, and nothing
changes. Another method on the path answers 405 `method_not_allowed`
with `Allow: GET, HEAD, PUT`.

### `GET /v1/station-profiles`

With the administrator token, `200 OK` and every profile the service read
at startup. The body is shown here with spaces and with one profile of
five; the service sends it compact:

```json
{
  "profiles": [
    {
      "id": "dc-150-ccs2",
      "title": "DC fast charger, 2 × CCS2, 150 kW shared",
      "current": "dc",
      "max_station_power_kw": 150,
      "protocol": "ocpp2.0.1",
      "connectors": [
        { "id": 1, "type": "ccs2", "max_power_kw": 150 },
        { "id": 2, "type": "ccs2", "max_power_kw": 150 }
      ]
    }
  ]
}
```

- The profiles come with AC stations first, then by
  `max_station_power_kw`, then by `id`: `ac-7-type2`, `ac-22-type2`,
  `dc-50-multi`, `dc-150-ccs2`, `dc-350-hpc`.
- The fields of each profile come in the order above. A power is a
  number in kW that need not be whole (`7.4`); a whole power is written
  without a fraction (`150`, not `150.0`).
- `title` is UTF-8 text and may hold letters of any language.
- A profile of `ocpp2.0.1` is listed, though a station with it cannot be
  started yet.

The fields of a profile, its rules and the built-in profiles are in
[station-simulator.md](station-simulator.md), "Station Profiles".

### `POST /v1/stations`

Request:

```json
{
  "name": "station-01",
  "profile": "dc-150-ccs2",
  "location": {
    "latitude": 50.4501,
    "longitude": 30.5234,
    "address": "Khreshchatyk St, 1, Kyiv"
  }
}
```

| Field | Rule |
|---|---|
| `name` | 1–32 characters: Latin letters, digits, `-`; unique. It is shown in the list and the log; the container is named by the id of the station, `evc-<id>`, and the process gets no name |
| `profile` | Id of a profile from `GET /v1/station-profiles`; default `ac-22-type2` |
| `location` | An object, required: the point of the station on the map |
| `location.latitude` | A number from −90 to 90, required |
| `location.longitude` | A number from −180 to 180, required |
| `location.address` | Text of up to 200 characters (Unicode code points, not bytes) without control characters, optional; any language and emoji are kept as they are |

A profile whose `protocol` is `ocpp2.0.1` is listed by
`GET /v1/station-profiles`, but a station with it is not started until the
service speaks OCPP 2.0.1: the request answers 400 `invalid_request`.

The service runs at most `EVC_MAX_STATIONS` stations, 20 when the variable
is not set. Every station in the list counts, whatever its state, until it
leaves the list; the check of the limit and the start of the station are
one step, so two requests at once cannot both take the last place.

The body is a JSON object; a field it does not know is not read. The
checks are made in this order, and the first one that fails gives the
reply. The `message` of a 400 reply names the field and the rule it
breaks, for example `The field location.latitude must be a number from
-90 to 90.`:

| Check | Reply |
|---|---|
| The body is at most 64 KiB; checked before the token | 413 `request_too_large` |
| The body is valid UTF-8 | 400 `invalid_request` |
| The body is a JSON object; `name` is text; `profile`, when it is there, is text; `location` is an object; its `latitude` and `longitude` are numbers; `address`, when it is there, is text | 400 `invalid_request` |
| `name` keeps its rule | 400 `invalid_request` |
| `latitude`, `longitude` and `address` keep their rules | 400 `invalid_request` |
| A profile has the id `profile` | 404 `profile_not_found` |
| The profile speaks `ocpp1.6` | 400 `invalid_request` |
| No other station has the name | 409 `station_name_taken` |
| Fewer than `EVC_MAX_STATIONS` stations are in the list | 429 `station_limit_reached` |
| The station program starts | 503 `station_runtime_unavailable`; the station is not in the list, and the details are only in the log of the service |

The service gives the station a token of 32 random bytes of the system,
which the station signs in with; no reply shows it. The reply comes once
the program of the station is started, without waiting for it to connect:
the station is `starting` until its boot notification is accepted
(`GET /v1/stations` follows it), and `failed` when that does not come
within 30 s.

Reply `202 Accepted`; `id` is `st-` and 4 hexadecimal digits, not used by
another station:

```json
{
  "id": "st-7f3a",
  "name": "station-01",
  "state": "starting",
  "created_at": "2026-12-20T10:20:30Z"
}
```

### `GET /v1/stations`

```json
{
  "stations": [
    {
      "id": "st-7f3a",
      "name": "station-01",
      "profile": "dc-150-ccs2",
      "location": { "latitude": 50.4501, "longitude": 30.5234, "address": "Khreshchatyk St, 1, Kyiv" },
      "state": "online",
      "last_heartbeat_at": "2026-12-20T10:25:00Z",
      "connectors": [
        {
          "id": 1,
          "type": "ccs2",
          "state": "charging",
          "session": {
            "id": "se-91c2",
            "started_at": "2026-12-20T10:21:10Z",
            "energy_wh": 3400,
            "power_kw": 98.5
          }
        },
        {
          "id": 2,
          "type": "ccs2",
          "state": "available",
          "session": null
        }
      ]
    }
  ]
}
```

The station state tells whether the station itself works (`starting`,
`online`, `offline`, `failed`, `stopping`); each connector has its own state
(`available`, `charging`, `faulted`). `session` is `null` when the connector
does not charge.

What is built of this body:

- `location` is the point the request of `POST /v1/stations` gave, with
  the same numbers (a whole `50` may come back as `50.0`) and the address
  as it was sent; `address` is `null` when the request had none. Every `session` is `null` until stations charge.
- `state` is `starting`, `online`, `offline` or `failed`, as the station
  connection below sets it, or `stopping` from a `DELETE` of the station
  until it leaves the list.
- `last_heartbeat_at` is the time of the last `Heartbeat` of the station,
  `null` before the first one.
- A connector is `unavailable` until the station reports it with
  `StatusNotification`; then its state is the word of the status of
  OCPP 1.6J: `Available` is `available`, `Faulted` is `faulted`,
  `SuspendedEV` is `suspended_by_car`, and so on.
- The stations come in the order they were added.

### `GET /v1/stations/{id}`

The station with the id, the same object as in the list:

```json
{
  "id": "st-7f3a",
  "name": "station-01",
  "profile": "ac-22-type2",
  "location": { "latitude": 50.4501, "longitude": 30.5234, "address": "вул. Хрещатик, 1, Київ 🔌" },
  "state": "online",
  "last_heartbeat_at": "2026-12-20T10:25:00Z",
  "connectors": [
    { "id": 1, "type": "type2", "state": "available", "session": null }
  ]
}
```

No station with the id: 404 `station_not_found`.

### `GET /v1/stations/{id}/events`

The event log of the station with the id: what happened to it since the
service put it in its list, newest first. The service keeps the last 200
events of each station in memory; an older event gives way to a new one,
and the log goes with the station when it leaves the list, or when the
service exits.

```json
{
  "station_id": "st-7f3a",
  "events": [
    { "time": "2026-12-20T10:26:00Z", "kind": "heartbeat_lost", "connector": null, "from": "online", "to": "offline" },
    { "time": "2026-12-20T10:20:32Z", "kind": "connector_changed", "connector": 1, "from": "unavailable", "to": "available" },
    { "time": "2026-12-20T10:20:31Z", "kind": "boot_notification", "connector": null, "from": "starting", "to": "online" },
    { "time": "2026-12-20T10:20:30Z", "kind": "started", "connector": null, "from": null, "to": "starting" }
  ]
}
```

Each event has its `time` in UTC to the second, its `kind`, the
`connector` it is about (null for the whole station), and the states
before and after it, `from` and `to`: of the station, or of the
connector for `connector_changed`. The kinds:

| `kind` | When it is written | `from` -> `to` |
| --- | --- | --- |
| `started` | The service put the station in its list | `null` -> `starting` |
| `boot_notification` | The station sent `BootNotification`; also a boot the service refuses, then `from` and `to` are the same | `starting` -> `online` |
| `state_changed` | Another message of the station changed its state | `offline` -> `online` |
| `heartbeat_lost` | An online station kept silent for 30 s | `online` -> `offline` |
| `boot_timeout` | No boot was accepted 30 s after the start | `starting` -> `failed` |
| `connector_changed` | A connector reported a state other than the one it had | `unavailable` -> `available` |
| `stop_requested` | A stop began: `DELETE /v1/stations/{id}`, or the service exits | `online` -> `stopping` |

A heartbeat, a status that repeats the state of its connector, and a
status of connector 0 or of a connector the station does not have write
no event. When the program of a station ends without a stop, its log
shows `heartbeat_lost` 30 s after its last message.

No station with the id: 404 `station_not_found`.

### `DELETE /v1/stations/{id}`

Stops the station with the id and takes it out of the list. The reply
comes at once, `202 Accepted`, with the station `stopping`:

```json
{
  "id": "st-7f3a",
  "name": "station-01",
  "state": "stopping"
}
```

From the `DELETE` on, the token of the station is refused: within a
second the service closes the connection of the station with the
WebSocket code 1000, on which the station program ends by itself, and a
new connection gets 401. The service then ends the program in the
background: a process gets 10 s to end by itself and is then ended by
force; a container gets `stop -t 10` and is then removed. Once the
program has ended, the station leaves `GET /v1/stations` and
`GET /v1/stations/{id}` answers 404; its place under `EVC_MAX_STATIONS`
is free again only then, not at the `DELETE`. On Windows a station that
ends by itself is gone in about two seconds.

| Check | Reply |
|---|---|
| A station has the id | 404 `station_not_found` |
| The station is not `stopping` already | 409 `station_busy`, "The station st-7f3a is stopping already." |

A program that cannot be ended, such as a container that cannot be
removed, does not keep the station: it leaves the list all the same, and
an `ERROR` line in the log of the service names what is left.

When the service exits on Ctrl+C, Ctrl+Break or SIGTERM, it stops every
station it started in the same way before it closes its port.

### WebSocket `/stations/{id}/connection`

A station opens one WebSocket connection to the path of its id. The
request that opens it carries the subprotocol and the credentials of the
station:

```text
GET /stations/st-7f3a/connection
Upgrade: websocket
Sec-WebSocket-Protocol: ocpp1.6
Authorization: Basic <Base64 of "st-7f3a:<token of the station>">
```

The service checks the request before it switches protocols:

| HTTP | `code` | When |
|---|---|---|
| 401 | `unauthorized` | No Basic credentials, a user name other than the id of the path, no station with the id, or another token; the header `WWW-Authenticate: Basic realm="stations"` names the scheme. An unknown id is refused as a wrong token is |
| 400 | `invalid_request` | `ocpp1.6` is not among the subprotocols of `Sec-WebSocket-Protocol` |

Otherwise the answer is `101 Switching Protocols` with
`Sec-WebSocket-Protocol: ocpp1.6`. A plain request to the path, without
the upgrade to WebSocket, answers 404 `route_not_found`, and so does a
request whose id is not 1 to 32 characters of `a`-`z`, `0`-`9` and `-`:
such an id is no station connection and never reaches the log. A second
connection of the same station replaces the first: the service closes the
first one with the code 1001 (Going Away) within a second. When the station
is stopped (`DELETE` above), the service closes its connection with the
code 1000 (Normal Closure) within a second; the station program takes only
this code as the order to end, and connects again after any other close.

Over the connection the station sends the frames of OCPP 1.6J as text,
and the service answers each CALL:

| CALL of the station | Answer of the service | Effect |
|---|---|---|
| `BootNotification` | `{"status":"Accepted","currentTime":"…","interval":10}`; `Rejected` for a `failed` station | `starting` or `offline` becomes `online` |
| `StatusNotification` | `{}` | The connector takes the state; `connectorId` 0, the whole station, changes no connector |
| `Heartbeat` | `{"currentTime":"…"}` | `last_heartbeat_at` |
| Another action | CALLERROR `NotImplemented` | None |
| A frame or a field that breaks OCPP 1.6J | CALLERROR `FormationViolation`, `ProtocolError` or a `...ConstraintViolation` of the field | None |
| A CALLRESULT or CALLERROR of the station, broken or not | None: OCPP-J answers only a CALL; a broken one is a line `ERROR` in the log | None |

Any message keeps the station alive. A station that has no boot accepted
30 s after it was put in the list becomes `failed`, for good; an `online`
station without any message for 3 × 10 s becomes `offline`, and `online`
again with its next message. A closed connection alone changes nothing.
Every frame, in both directions, is a line in the log of the service; the
token never is.

### `POST /v1/stations/{id}/sessions`

```json
{ "connector": 1 }
```

## Errors

Every error has the same body, with
`Content-Type: application/json; charset=utf-8`; it is shown here with
spaces, the service sends it compact. `code` is a fixed word a program
compares; `message` is a sentence for a person and may hold any text:

```json
{
  "error": {
    "code": "station_not_found",
    "message": "No station with id st-0000."
  }
}
```

| HTTP | `code` | When |
|---|---|---|
| 400 | `invalid_request` | The body is not valid JSON or a field breaks its rule; a station of a profile the service does not speak yet; a station connection without the subprotocol `ocpp1.6`; a request to `/mcp` whose header `MCP-Protocol-Version` names a version the service does not speak |
| 401 | `unauthorized` | No token or a wrong token; the header `WWW-Authenticate` names the scheme: `Bearer` for `/v1/`, `Basic` for a station connection |
| 403 | `forbidden` | The role may not do this |
| 403 | `origin_not_allowed` | A request to `/mcp` carries the header `Origin`, as a web page sends it |
| 404 | `route_not_found` | No route has the path of the request |
| 404 | `file_not_found` | The page has no such file under `/ui/`, or the path could leave its folder |
| 405 | `method_not_allowed` | The path is known, but not with this method; the header `Allow` lists the methods |
| 404 | `station_not_found` | No station with this id |
| 409 | `station_name_taken` | A station with this name exists |
| 413 | `request_too_large` | The body of the request is longer than 64 KiB (65 536 bytes); the body is not read, whatever the method and the path |
| 404 | `profile_not_found` | No station profile with this id |
| 409 | `station_busy` | The action does not fit the current state: a `DELETE` of a station that is `stopping` already |
| 429 | `station_limit_reached` | `EVC_MAX_STATIONS` stations are in the list already |
| 500 | `internal_error` | Unexpected failure; the details are only in the server log |
| 503 | `station_runtime_unavailable` | The station program or the container tool cannot be started |

## MCP Endpoint

`POST /mcp` is the endpoint of the Model Context Protocol (MCP): an AI
client reads the tools of the service there and calls them. It offers
what the API offers and nothing more: each tool sends the same request to
the same `/v1/` route as the page, so the checks, the limits and the
replies are the same. The input schemas of the tools are in
[mcp/README.md](../mcp/README.md).

### Transport and protocol version

- The transport is Streamable HTTP. Each JSON-RPC 2.0 message of the
  client is the body of one `POST /mcp`, one message to a request. A
  request gets `200` and one JSON-RPC response, with
  `Content-Type: application/json; charset=utf-8`; the service never
  answers with a stream (`text/event-stream`). A notification, or a
  response of the client, gets `202 Accepted` without a body.
- `GET /mcp`, and every method other than `POST`, answers 405
  `method_not_allowed` with `Allow: POST`: the service sends nothing by
  itself, so it opens no stream.
- There are no sessions: the service gives no `Mcp-Session-Id` and does
  not read one. Each request stands alone, so a request before
  `initialize` is answered too.
- A batch, a JSON array of messages, is refused with `-32600`.
- The service speaks MCP `2025-11-25`, the newest version with the
  `initialize` handshake, and takes `2025-06-18` too, whose messages
  over this transport are the same. `2025-03-26` is not spoken: it asks
  a server to accept a batch. `initialize` answers the version the
  client asks for when it is one of these two, and `2025-11-25` for any
  other; a client that does not speak it ends the connection.
- The header `MCP-Protocol-Version`, which a client sends after
  `initialize`, must be one of the two versions; any other is 400
  `invalid_request` with the error body of the API, before the message
  is read: "The MCP protocol version 2026-07-28 is not spoken; the
  service speaks 2025-11-25 and 2025-06-18.". Without the header the
  request is answered.
- MCP `2026-07-28` and newer, which drop `initialize` and `ping`, are not
  spoken. A client of such a version sends its version in
  `MCP-Protocol-Version`, gets the 400 above, and a client that also
  speaks an older version goes on with `initialize`.
- The body is at most 64 KiB, as for every route; a longer one is 413
  `request_too_large`.

### Access

- Every request to `/mcp`, of any method, also to a path that starts with
  `/mcp`, carries the administrator token as `/v1/` does:
  `Authorization: Bearer <EVC_ADMIN_TOKEN>`. Without it, with another
  scheme or with another token the answer is 401 `unauthorized` with
  `WWW-Authenticate: Bearer` and the error body of the API, before the
  message in the body is read.
- A request with the header `Origin` is 403 `origin_not_allowed`, checked
  after the token. A browser adds `Origin` to every `POST`, so no web
  page can use the endpoint, also not one that reaches the service under
  another host name; an MCP client that is a program sends no `Origin`.

### Methods

| Method | `params` | `result` |
|---|---|---|
| `initialize` | `protocolVersion` (text, required), `capabilities`, `clientInfo` | `protocolVersion`, `capabilities: {"tools": {}}`, `serverInfo` with the name `ev-charging-lab` and the version of the product |
| `notifications/initialized` | none | none: `202` without a body |
| `ping` | none | `{}` |
| `tools/list` | `cursor` is not read: the list is one page | `{"tools": [...]}`, the tools by name, as in the table of tools below |
| `tools/call` | `name` (text, required), `arguments` (object) | the result of the tool |

Every other notification gets `202` and is not read; every other request
is `-32601`. `params`, when it is there, is an object.

```json
{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-11-25","capabilities":{},"clientInfo":{"name":"curl","version":"1"}}}
```

```json
{"jsonrpc":"2.0","id":1,"result":{"protocolVersion":"2025-11-25","capabilities":{"tools":{}},"serverInfo":{"name":"ev-charging-lab","version":"0.5.0"}}}
```

The `id` of a request is text or a whole number, `0` too; the response
carries the same `id`. A message without `id` is a notification.

### Errors of the endpoint

There are two kinds of errors.

A JSON-RPC error: the message cannot be read, or the method or its
`params` are wrong. The HTTP status is `200`, and the body is a JSON-RPC
response with `error`; `id` is `null` when the `id` of the request could
not be read:

```json
{"jsonrpc":"2.0","id":2,"error":{"code":-32601,"message":"No method is named nope."}}
```

| `code` | When |
|---|---|
| `-32700` | The body is not valid UTF-8 or not valid JSON |
| `-32600` | A batch; not a JSON object; `jsonrpc` is not `"2.0"`; `id` is not text or a whole number; `method` is not text; `params` is neither an object nor an array; neither `method` nor `result` or `error` with an `id` |
| `-32601` | No method has the name |
| `-32602` | `params` is not an object; `initialize` without `protocolVersion` as text; `tools/call` without `name` as text, with the name of no tool, or with `arguments` that are not an object |
| `-32603` | The service failed to answer: "The service failed to answer the request."; the details are only in its log, as an `ERROR` line with the id and the method of the request |

A tool error: the tool ran, and its route answered with an error, or
the tool refused an argument of its path. The result is a normal
response with `isError: true`, and its text and its `structuredContent`
are the error body of the API, so the model reads the `code` and the
`message` and can act on them:

```json
{"jsonrpc":"2.0","id":3,"result":{"content":[{"type":"text","text":"{\"error\":{\"code\":\"station_not_found\",\"message\":\"No station with id st-0000.\"}}"}],"structuredContent":{"error":{"code":"station_not_found","message":"No station with id st-0000."}},"isError":true}}
```

HTTP statuses other than `200` and `202` come only from the transport:
401, 403, 400 for `MCP-Protocol-Version`, 405 and 413.

### Tools

Built: `list_station_profiles`, `list_stations` and `get_station`, the
tools that only read, and `start_station` and `stop_station`, which
start and stop a station as the page does.

| Tool | Arguments | Route | Text of the result |
|---|---|---|---|
| `get_station` | `id` | `GET /v1/stations/{id}` | the station |
| `list_station_profiles` | none | `GET /v1/station-profiles` | `{"profiles": [...]}` |
| `list_stations` | none | `GET /v1/stations` | `{"stations": [...]}` |
| `start_station` | `name`, `profile`, `location` | `POST /v1/stations` | the new station, `starting`, then a note |
| `stop_station` | `id` | `DELETE /v1/stations/{id}` | the station, `stopping`, then a note |

Each tool is described by a JSON file of its own in the folder `mcp`
next to the program, which the build copies from `mcp/` of the
repository: its name, title, description, input schema and route. The
service reads the files once, at its start and with `--check-config`; a
broken file is a settings error with code 2
([mcp/README.md](../mcp/README.md) has the format). `tools/list` gives
the tools by name, each with `name`, `title`, `description` and
`inputSchema`:

```json
{"jsonrpc":"2.0","id":3,"method":"tools/list"}
```

```json
{"jsonrpc":"2.0","id":3,"result":{"tools":[{"name":"get_station","title":"Get a station","description":"Get one charging station by its id, ...","inputSchema":{"type":"object","properties":{"id":{"type":"string","pattern":"^st-[0-9a-f]{4}$","description":"..."}},"required":["id"]}},{"name":"list_station_profiles",...},{"name":"list_stations",...}]}}
```

A tool sends the request of its route through the same router as a
client of the API, with the token of the request to `/mcp`, so the guard
of `/v1/` and the route check it as they check a request of the page.
The result holds the body of the reply of the route as it is, once as
one text and once as `structuredContent`, the same JSON as an object:

```json
{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"list_stations","arguments":{}}}
```

```json
{"jsonrpc":"2.0","id":4,"result":{"content":[{"type":"text","text":"{\"stations\":[]}"}],"structuredContent":{"stations":[]},"isError":false}}
```

`isError` is `false` for a reply `2xx` and `true` for any other; then
the text is the error body of the API with its `code` and `message`.
`arguments` may be left out; it is then an empty object. An argument the
schema of the tool does not name is not read.

A tool checks the arguments that make its path, such as the `id` of
`get_station`, before it sends anything: one that is missing, not text
or not of its pattern `^st-[0-9a-f]{4}$` is a tool error
`invalid_request` with the message "The field id is required.", "The
field id must be text." or "The field id must match
^st-[0-9a-f]{4}$.". The other arguments go to the route as its body,
for a route that takes one, and the route checks them as it checks a
body.

`start_station` sends `name`, `profile` and `location` as the body of
`POST /v1/stations`, as they are, and `stop_station` sends
`DELETE /v1/stations/{id}`. So the checks of the page hold for them in
the same order: the rules of the fields, the profile, the name that no
other station has, `EVC_MAX_STATIONS` and the start of the program; the
tool error carries the `code` and the `message` of the route, such as
`station_name_taken`, `station_limit_reached` or `station_busy`. Both
answer at once and do not wait for the station. After a success the
result has a second text, the note of the tool, which tells the model
what to call next:

```json
{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"start_station","arguments":{"name":"Kyiv-01","location":{"latitude":50.4501,"longitude":30.5234,"address":"Київ, Хрещатик"}}}}
```

```json
{"jsonrpc":"2.0","id":5,"result":{"content":[{"type":"text","text":"{\"id\":\"st-7f3a\",\"name\":\"Kyiv-01\",\"state\":\"starting\",\"created_at\":\"2026-12-20T10:20:30Z\"}"},{"type":"text","text":"The station is starting. Call get_station with its id to see when it is online."}],"structuredContent":{"id":"st-7f3a","name":"Kyiv-01","state":"starting","created_at":"2026-12-20T10:20:30Z"},"isError":false}}
```

The note of `stop_station` is "The station is stopping. Call
list_stations to see when it has left the list.".
