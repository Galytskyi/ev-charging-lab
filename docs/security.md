# Security

> **Status:** the check of the paths of the page files, the limit of
> 64 KiB on a request body, the check of every field of a new station,
> of the number of stations and of the setting of the languages, the administrator token on every `/v1/`
> path, the check of the id and the token of a station connection, the
> start of a station as a process or a container with its token in its
> environment alone, the stop of a station, which takes its token at
> once, and error replies without paths or messages of a tool are
> built, and the pre-commit hook stops a
> secret; the container runtime is not yet checked on a Linux host. The
> roles and the other controls are design. Each
> control below is marked as implemented once its code and test exist.

## Roles

| Role | May do |
|---|---|
| Administrator | Everything: start and stop stations, manage users and settings (including the languages users may choose), use `/mcp` |
| Mechanic / operator | See all stations and sessions, see errors, finish a session |
| Driver / user | See free stations, start and finish own charging |

The first version has fixed users from the settings and a token per user in
the `Authorization: Bearer` header. Sign-in with passwords and a user list in
PostgreSQL come later. Before the users, there is one token: the
administrator token from the variable `EVC_ADMIN_TOKEN`. The variable is
required: without it, or with an empty value, the service and
`--check-config` stop with code 2. The token is made of the characters a
token in the header may have, `A`-`Z`, `a`-`z`, `0`-`9` and
`- . _ ~ + / =`, and every request to a `/v1/` path must carry it as
`Authorization: Bearer <token>`.

A station is not a user: it signs in with HTTP Basic in the request that
opens its WebSocket connection. The user name is the station id, the
password is the token of that station, which the service gave it when it
started the station (OCPP 1.6J, security profile 1).

## Controls

| Area | Control | Status |
|---|---|---|
| Input | The server checks every field: type, length, range, allowed characters | implemented for the two routes that take a body, `POST /v1/stations` and `PUT /v1/languages`: the body must be valid UTF-8, checked before the JSON is read, and one JSON object; each field must have its type. For a station: the name 1 to 32 of `A`-`Z`, `a`-`z`, `0`-`9` and `-`; the latitude from −90 to 90 and the longitude from −180 to 180; the address at most 200 characters, counted as code points and not as bytes, without control characters. For the languages: `allowed` a list of 1 or more codes in quotes, each the code of a translation file the service read and none twice, and `default` a code in quotes that is one of `allowed`. A field that breaks a rule is 400 `invalid_request`, and the message names the field and the rule, never a path or the text of a tool |
| Input | The number of stations is limited | implemented: at most `EVC_MAX_STATIONS` stations, 20 by default; the limit is checked under the same lock that puts a station in the list, so two requests at once cannot both take the last place; one more is 429 `station_limit_reached` |
| Input | A request body above 64 KiB is refused | implemented: the server reads at most 64 KiB of a body, before it checks a token or finds a route; a longer body is not read and is 413 `request_too_large` for every method and path |
| Input | The page files are read only inside the folder `ui` next to the program: a path with `..`, `.`, `//`, `\` or `:`, plain or percent-encoded, is 404, and the file found on the disk must lie inside the folder | implemented |
| Access | Every `/v1/` path, also one no route has, needs `Authorization: Bearer` with the administrator token; no token, another scheme or another token is 401 `unauthorized`. The token is compared in a time that depends only on the length of the expected token, not on where the first difference is | implemented |
| Access | Every `/v1/` route checks the role before it acts | planned |
| Access | `/mcp` needs the administrator token | implemented: every path that starts with `/mcp`, of any method, has the same check as `/v1/`; no token, another scheme or another token is 401 `unauthorized` before the message is read |
| Access | No web page reaches `/mcp`: a request with the header `Origin`, which a browser adds to every `POST`, is refused, also from a host name made to point at the service | implemented: 403 `origin_not_allowed`, checked after the token |
| Access | `PUT /v1/languages` and every other settings route need the administrator role | implemented for the token: like every `/v1/` path, `PUT /v1/languages` needs the administrator token, and without it is 401 `unauthorized` and changes nothing; the check of the role is planned with the roles |
| Stations | Each station connects with its own token, sent as HTTP Basic with the station id as the user name; a wrong id or token refuses the connection with 401 before it opens, an unknown id answers as a wrong token does, and the token is compared in a time that does not depend on where it differs | implemented: the service gives each station it starts a token of 32 random bytes of the system |
| Stations | A stopped station loses its token at once: its open connection is closed and a new one is refused | implemented: from `DELETE /v1/stations/{id}` on, the station is `stopping` and has no token; its connection is closed with code 1000 within a second and a new one is 401 |
| Stations | A process is ended only through the handle the service got when it started it, never by its name or process id | implemented: the process runtime ends a station process through its handle after 10 s, when it has not ended by itself |
| Stations | The process runtime starts only the configured `EVC_STATION_EXECUTABLE`; the container runtime only the `ev-charging-station` image, with fixed limits on memory and CPU | implemented for both runtimes: the container runtime starts only `EVC_STATION_IMAGE`, a name that cannot start with `-`, with `--pull never`, 64 MB of memory and half a processor; checked on Windows against a fake container command, not yet on a Linux host |
| Stations | Arguments go to the process or the container tool as a list of values; values from a request never become a shell command or a container option | implemented for both runtimes, through one function that starts a program with a list of arguments (`CreateProcessW` with quoted arguments on Windows, `posix_spawnp` on Linux). The process runtime gives the program no argument, and the settings of the station, among them its token, go in its environment; no other variable of the service, the administrator token included, reaches it. The container runtime builds every argument from the settings and the id the service made, passes `-e NAME` without a value, and puts the values, the token among them, only in the environment of the container command, which gets no `EVC_` variable of the service |
| Stations | Station containers run in their own network and publish no port | implemented: each container joins `evc-stations` and publishes no port; not yet checked on a Linux host |
| Errors | The reply never shows paths, stack traces or messages of the container tool; they go to the server log | implemented for the routes that are built: a station whose program cannot be started is 503 `station_runtime_unavailable` with a fixed message, and what the runtime said goes to the log alone; a handler that fails is 500 `internal_error` with a fixed message, and the exception goes to the log; the message of a 400 is made by the service and names the field and its rule |
| Secrets | Tokens come from environment variables, never from git; a pre-commit hook stops a commit with a secret | hook in place; the administrator token comes from `EVC_ADMIN_TOKEN`; a station token is made by the service and lives only in its memory and in the environment of its station |
| Logs | Tokens are never written to the log | implemented for the administrator token: no log line, error message or reply shows it, and `--check-config` prints `EVC_ADMIN_TOKEN=<hidden>`; implemented for the station tokens: the log of a connection, of its frames and of the start of a station holds no token, and no reply shows it |

## Known Risk: Container Access

On Linux, access to Docker equals root access on the host; rootless Podman
limits it to the user. The service therefore:

- runs as a user of its own, with rootless Podman or in the `docker` group, on a host used only
  for the simulation;
- uses only the container commands it needs: `run`, `stop` and `rm` for
  the container of a station (`rm -f` for one whose `run` failed), and
  `network inspect` and `network create` for the network `evc-stations`;
- is never exposed to the internet in this form.
