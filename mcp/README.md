# mcp

The tools the service offers at `POST /mcp`, the endpoint of the Model
Context Protocol. The transport, the methods, the access and the errors
of the endpoint are in [docs/api.md](../docs/api.md), "MCP Endpoint".

Each tool is a JSON file of this folder, named after the tool:
[list_station_profiles.json](list_station_profiles.json),
[list_stations.json](list_stations.json),
[get_station.json](get_station.json),
[start_station.json](start_station.json) and
[stop_station.json](stop_station.json). The build copies the folder to the
folder `mcp` next to the program, and the service reads every `*.json`
file there once, at its start and with `--check-config`; this README is
not read. `--check-config` prints the names of the tools:

```text
MCP tools in <folder>/mcp: get_station, list_station_profiles, list_stations, start_station, stop_station
```

## The file of a tool

```json
{
  "schema_version": 1,
  "name": "get_station",
  "title": "Get a station",
  "description": "Get one charging station by its id, such as st-7f3a: ...",
  "inputSchema": {
    "type": "object",
    "properties": {
      "id": { "type": "string", "pattern": "^st-[0-9a-f]{4}$", "description": "..." }
    },
    "required": ["id"]
  },
  "route": { "method": "GET", "path": "/v1/stations/{id}" },
  "success_note": "..."
}
```

| Field | Rule |
|---|---|
| `schema_version` | `1`, the version of this format; another one is refused |
| `name` | The name an AI client calls: a Latin letter in lower case, then such letters, digits and `_`, at most 64; the same as the name of the file without `.json` |
| `title` | The name a client shows a person; text, not empty |
| `description` | What the model of the client reads to pick the tool: what it does, what it gives back, and what it does not do; text, not empty |
| `inputSchema` | The JSON Schema of the arguments, given to the client as it is: `type` `"object"`, `properties` an object of objects, `required` names of `properties` |
| `route.method` | `GET`, `POST`, `PUT` or `DELETE` |
| `route.path` | A path under `/v1/`, without a query; a part `{name}` is the argument `name`, which must be in `required`, of `type` `"string"` and with a `pattern`, a regular expression of ECMAScript |
| `success_note` | May be left out. A sentence for the model that the result carries after the body when the route answers with success, such as what to call next; text, not empty |

A field the format does not name is not read. A file that breaks a rule
stops the service with code 2 and an `ERROR` line that names the file
and the field:

```text
ERROR MCP tool <folder>/mcp/get_station.json: inputSchema.properties.id.pattern: is required for a part of route.path
```

## What a tool does

`tools/list` gives the tools by name, each as an object with `name`,
`title`, `description` and `inputSchema`. A tool repeats its route
exactly: it sends the same request, with the token of the request to
`/mcp`, through the router of the service, and its result is the body of
the reply of the route, as one text and as `structuredContent`. When the route answers with success and the tool
has a `success_note`, the note follows as a second text. `isError` is
`true` when the route answers with an error; then the body is the error
body of the API, with its `code` and `message`, and no note follows.

A tool checks the arguments that make its path, such as the `id` of a
station, against their schema: one that is missing, not text or not of
its pattern is a tool error `invalid_request` that names the field, and
no request is sent. The other arguments named in `properties` go to the
route as its body, for `POST` and `PUT`; `GET` and `DELETE` send no
body; a route such as `POST /v1/stations` checks them as it checks the
body of any client. A field the schema does not name is not read.

## list_station_profiles

Route: `GET /v1/station-profiles`, no arguments. Result:
`{"profiles": [...]}`.

## list_stations

Route: `GET /v1/stations`, no arguments. Result: `{"stations": [...]}`,
an empty list when no station runs.

## get_station

Route: `GET /v1/stations/{id}`, with `id`, `st-` and 4 hexadecimal digits
in lower case. Result: the station; an unknown id is a tool error
`station_not_found`, an id that is not of the pattern a tool error
`invalid_request`.

## start_station

Route: `POST /v1/stations`, with the arguments `name`, `profile` and
`location` as its body, as they are: `location` is the object with
`latitude`, `longitude` and `address`. Their rules are those of the
route; the schema below tells the model about them, and the route
checks them:

```json
{
  "type": "object",
  "properties": {
    "name": { "type": "string", "pattern": "^[A-Za-z0-9-]{1,32}$", "description": "..." },
    "profile": { "type": "string", "description": "..." },
    "location": {
      "type": "object",
      "properties": {
        "latitude": { "type": "number", "minimum": -90, "maximum": 90 },
        "longitude": { "type": "number", "minimum": -180, "maximum": 180 },
        "address": { "type": "string", "maxLength": 200 }
      },
      "required": ["latitude", "longitude"]
    }
  },
  "required": ["name", "location"]
}
```

Result: the body of the `202` of the route, the new station with `id`,
`name`, `state: "starting"` and `created_at`, then the note "The station
is starting. Call get_station with its id to see when it is online.".
The tool does not wait for the station. An address in any language
reaches the list as it is. A field that breaks its rule is a tool error
`invalid_request` with the message of the route, such as "The field
name must be 1 to 32 characters: Latin letters, digits and -."; an
unknown profile is `profile_not_found`, a profile whose protocol is
not `ocpp1.6` `invalid_request`, a taken name
`station_name_taken`, the limit `EVC_MAX_STATIONS` `station_limit_reached`,
and a station program that cannot be started
`station_runtime_unavailable`.

## stop_station

Route: `DELETE /v1/stations/{id}`, with `id`, `st-` and 4 hexadecimal
digits in lower case. Result: the body of the `202` of the route, the
station with `state: "stopping"`, then the note "The station is
stopping. Call list_stations to see when it has left the list.". The
station leaves the list once its program has ended. An unknown id is a
tool error `station_not_found`, a station that is stopping already
`station_busy`, an id that is not of the pattern `invalid_request`.

## Connect Claude Code

[.mcp.json](../.mcp.json) at the root of the repository names the server
`ev-charging` for Claude Code started in the repository: the transport
`http`, the address `http://localhost:8080/mcp`, and the header
`Authorization: Bearer ${EVC_ADMIN_TOKEN}`. Claude Code puts the value of
the variable `EVC_ADMIN_TOKEN` of its own environment into the header, so
the file holds no token. Another MCP client connects in the same way: it
sends each message as a `POST` to that address, with that header.

1. Start the service, from the repository root in Git Bash:
   `bash tools/service-start.sh`. The service takes its token from
   `EVC_ADMIN_TOKEN`; `tools/service-stop.sh` stops it again.
2. Set the same `EVC_ADMIN_TOKEN` in the environment from which Claude
   Code starts, then start Claude Code in the repository.
3. Claude Code asks once whether to use the server `ev-charging` of
   `.mcp.json`; allow it. Until then `claude mcp list` shows it as
   "Pending approval".
4. `/mcp` shows `ev-charging` connected, with the five tools above.

When `EVC_ADMIN_TOKEN` is not set in the environment of Claude Code, or
differs from that of the service, the service answers `401 unauthorized`
and `/mcp` shows the server as failed, with no tools. The service listens
on `EVC_PORT`; on a port other than `8080` the address in `.mcp.json`
changes with it.

### Check it

Ask in plain words, for example "start 3 stations of the profile
dc-50-multi in Kyiv": Claude calls `start_station` three times, then
`list_stations`, and the three stations are `online` in
`GET /v1/stations`, each with its process `ev-charging-station.exe`. "Which
stations run?" calls `list_stations`; "stop them all" calls
`stop_station` for each, and the list is empty. Asking for more stations
than `EVC_MAX_STATIONS` (`20` unless set) starts that many; each one more
is the tool error `station_limit_reached`, and Claude says so. Only the
profiles whose protocol is `ocpp1.6` start; for another one, such as
`dc-150-ccs2`, Claude reports the error `invalid_request`.

The same check runs without a person in the conversation, with the tools
of this server allowed and no others:

```bash
claude -p --mcp-config .mcp.json --strict-mcp-config \
  --allowedTools mcp__ev-charging "Which stations run?"
```

Stop the stations of a check at its end, and then the service.
