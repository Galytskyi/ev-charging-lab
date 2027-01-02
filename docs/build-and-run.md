# Build and Run

> **Status:** see [roadmap.md](roadmap.md), "Current Baseline".

## Requirements

| | Linux (main) | Windows (development) |
|---|---|---|
| Compiler | GCC 11 or newer | Visual Studio 2019 (Visual Studio 2022 also builds the project) |
| Build | CMake 3.20+, Ninja | CMake 3.20+ |
| Stations | Containers through Docker or Podman 4+ | Local processes, no container tool needed |

## Third-Party Libraries

The build downloads nothing: an unchanged copy of each library lives in
`third_party/`, and the code reaches it only through a wrapper target of
`cmake/dependencies.cmake`. A library is updated in a change of its own.

| Library | Version | Copy in | Used for |
|---|---|---|---|
| cpp-httplib | 0.72.0 | `third_party/cpp-httplib/` | HTTP server, WebSocket server and client |
| nlohmann-json | 3.12.0 | `third_party/nlohmann-json/` | JSON |
| GoogleTest | 1.18.0 | `third_party/googletest/` | Unit tests |

## Build on Linux

```bash
cmake --preset linux-release
cmake --build --preset linux-release
ctest --preset linux-release
```

The service is `out/build/linux-release/src/ev-charging-service`, the test
program `out/build/linux-release/tests/ev_charging_tests`.

## Build on Windows

In PowerShell from the repository root:

```powershell
cmake --preset windows-vs2019-release
cmake --build --preset windows-vs2019-release
ctest --preset windows-vs2019-release
```

The service is `out\build\windows-vs2019-release\src\Release\ev-charging-service.exe`,
the test program `out\build\windows-vs2019-release\tests\Release\ev_charging_tests.exe`.
Visual Studio keeps the Release build in a folder `Release` of its own.

Every build also copies the page files of `frontend/` to the folder `ui`
next to the program: `out\build\windows-vs2019-release\src\Release\ui`
on Windows, `out/build/linux-release/src/ui` on Linux. The service serves
them at `/ui/` from there, so a copy of the program takes the folder `ui`
with it. The build copies the station profiles of `station/profiles/` to
the folder `profiles` and the descriptions of the MCP tools of `mcp/` to
the folder `mcp` next to the program the same way; the service needs
both to start.

```powershell
.\out\build\windows-vs2019-release\src\Release\ev-charging-service.exe --version
```

prints the first line of the log and then `ev-charging-service 0.5.0`, the
version from the root `CMakeLists.txt`.

Visual Studio 2019 is the main version: the project is developed and checked with it. GitHub Actions has only Visual Studio 2022, so the continuous integration builds the same sources with the preset `windows-vs2022-release` (generator "Visual Studio 17 2022"). The code must build without warnings on both: every header it uses is included explicitly, and nothing that Visual Studio 2022 marks as deprecated is used.

## Station Image (Linux)

The image copies the station program of the Linux build, so the build comes
first; then, from the repository root:

```bash
umask 077
podman build -f docker/station.Dockerfile -t ev-charging-station:dev .
```

`docker build` takes the same arguments. The image holds only
`/usr/local/bin/ev-charging-station`, run by the user `station` (uid 10001), not
root, and carries the label `ev-charging=1`. Its base is
`docker.io/library/rockylinux:8-minimal`, so the program must be built
against glibc 2.28 or older. [docker/README.md](../docker/README.md) has the
details.

## Linux Package of GitHub Actions

The workflow [.github/workflows/package.yml](../.github/workflows/package.yml)
builds the Linux programs for deployment and keeps them as an artifact of
the run for 7 days. It runs on every push to any branch and on request:
the Actions tab, the workflow "Package", "Run workflow", and the branch to
build.

The programs are built in a `rockylinux:8` container, with GCC 13 of
`gcc-toolset-13` and the preset `linux-release`, and all tests run there. A
Linux program needs the C library (glibc) of the system it was built on or
a newer one; Rocky Linux 8 has glibc 2.28, so the programs run on RHEL 8,
on Ubuntu 24.04 and in any image with glibc 2.28 or newer. The log of the
step "Show the C library the programs need" names the newest glibc each
program uses.

The artifact is at the bottom of the summary of the run, or comes with
`gh run download <run id>`:

```text
ev-charging-linux-<version>-<commit>.zip       what GitHub gives
+-- ev-charging-linux-<version>-<commit>.tgz   keeps the modes of the files
    +-- ev-charging/
        +-- VERSION.txt                    version, commit, branch or tag, date of the build
        +-- SHA256SUMS                     checksums of every file
        +-- ev-charging-service            the service
        +-- ev-charging-station            the station program
        +-- ev-charging-station-image.tar  the station image, ev-charging-station:dev
        +-- ui/                            the page, from frontend/
        +-- profiles/                      the station profiles, from station/profiles/
        +-- mcp/                           the descriptions of the MCP tools, from mcp/
```

The zip does not keep the mode that lets a file run, so the files are in a
`.tgz` inside it. The folders `ui`, `profiles` and `mcp` lie next to the
service, where it looks for them. On a Linux host:

```bash
umask 077
tar -xzf ev-charging-linux-<version>-<commit>.tgz
(cd ev-charging && sha256sum -c SHA256SUMS)
podman load -i ev-charging/ev-charging-station-image.tar
ev-charging/ev-charging-service --check-config
```

`docker load` takes the same file. The service then starts every station
as a container of the loaded image.

### Releases

An artifact is gone after 7 days. A package to keep is published as a
release of the repository: the tab Code, the block "Releases" on the right,
or `github.com/Galytskyi/ev-charging-lab/releases`. A release shows its
date, its tag and the commit it was built from, and holds the `.tgz` of the
package; it stays until someone deletes it.

A pushed tag publishes the release. The tag is `v` and the version of the
root `CMakeLists.txt`; another version stops the job "Publish the release"
with an error:

```bash
git tag v0.5.0
git push github v0.5.0
```

Tags are pushed one at a time: GitHub starts no workflow for a push of
more than three tags at once.

The same is done from the page of GitHub, without git: the tab Actions,
the workflow "Package", "Run workflow", the branch to build, a tick in
"Publish the package as a release", and the tag, or nothing for
`v<version>`. The workflow puts the tag on the commit it built and
publishes the release; a tag that exists already is refused, so a
release is never moved to another commit.

A tag with a hyphen, such as `v0.5.0-rc1`, is a trial build: it is
published as a pre-release, and only the last 5 trial builds are kept
(`KEEP_PRERELEASES` in the workflow); older ones are deleted with their
tags. A version without a hyphen is never deleted by the workflow. Several
releases are deleted at once with `gh`, for example every trial build:

```bash
gh release list --repo Galytskyi/ev-charging-lab --limit 1000 --json tagName,isPrerelease \
    --jq '.[] | select(.isPrerelease) | .tagName' |
    xargs -n 1 gh release delete --repo Galytskyi/ev-charging-lab --yes --cleanup-tag
```

## Run

The program takes one argument at most:

| Argument | What it does | Exit code |
|---|---|---|
| none | Reads the settings, the station profiles and the MCP tools and runs the service until it is stopped | `0` after a stop, `1` when the port is taken, `2` on a settings, profile or tool error |
| `--check-config` | Reads the settings, the station profiles and the MCP tools, prints them and exits; nothing is started | `0`, or `2` on a settings, profile or tool error |
| `--version` | Prints the name and the version, `ev-charging-service 0.5.0`, and exits | `0` |
| `--help` | Prints the arguments, the settings and the exit codes, and exits | `0` |

Without an argument the service reads the settings, the station
profiles and the descriptions of the MCP tools, refuses a wrong one with
code 2, and otherwise listens on
`EVC_PORT` of every network interface (`0.0.0.0`) until it is stopped:

```text
2026-12-20T10:20:30Z INFO ev-charging-service 0.5.0 runs from <folder>
2026-12-20T10:20:30Z INFO listening on 0.0.0.0:8080
2026-12-20T10:25:00Z INFO stopped; the port 8080 is closed
```

The service stops on Ctrl+C or Ctrl+Break in its console, and on SIGINT
or SIGTERM on Linux: it closes the port, writes the last line above and
exits with code 0. When another program holds the port, the service
writes an `ERROR` line and exits with code 1:

```text
2026-12-20T10:20:30Z ERROR cannot listen on 0.0.0.0:8080: another program holds the port, or the system does not allow it; set EVC_PORT to a free port
```

On Windows, from the repository root, with a token of your own choice and
the station program of the same build:

```powershell
$env:EVC_ADMIN_TOKEN = "dev-token"
$env:EVC_STATION_EXECUTABLE = "$PWD\out\build\windows-vs2019-release\station\Release\ev-charging-station.exe"
.\out\build\windows-vs2019-release\src\Release\ev-charging-service.exe
```

On Windows the stations run as processes of `EVC_STATION_EXECUTABLE`,
which the service starts on `POST /v1/stations`. The output of each
station goes to `logs/stations/<id>.log` in the folder of the program.
When the service stops, it stops its stations as `DELETE
/v1/stations/{id}` does; when it ends in any other way, also by force,
Windows ends them, since they are in a job object of the service.

On the first start Windows Firewall may ask whether the program may
listen on the network; the checks on this computer go to `localhost` and
need no permission.

Check the settings without starting the server:

```bash
EVC_ADMIN_TOKEN=dev-token out/build/linux-release/src/ev-charging-service --check-config
```

```powershell
$env:EVC_ADMIN_TOKEN = "dev-token"
$env:EVC_STATION_EXECUTABLE = "$PWD\out\build\windows-vs2019-release\station\Release\ev-charging-station.exe"
.\out\build\windows-vs2019-release\src\Release\ev-charging-service.exe --check-config
```

`--check-config` prints each setting on a line of its own, `NAME=value`;
a value the service takes because its variable is not set is marked
`(default)`, and the token is never shown. `EVC_STATION_EXECUTABLE` is
printed, as a full path, only when the stations run as processes;
`EVC_CONTAINER_COMMAND` and `EVC_STATION_IMAGE` only when they run as
containers. The last
two lines name the folder of the station profiles and their ids, and the
folder of the MCP tools and their names; on Windows:

```text
2026-12-20T10:20:30Z INFO ev-charging-service 0.5.0 runs from <folder>
EVC_PORT=8080 (default)
EVC_ADMIN_TOKEN=<hidden>
EVC_MAX_STATIONS=20 (default)
EVC_STATION_RUNTIME=process (default)
EVC_STATION_EXECUTABLE=<repository>\out\build\windows-vs2019-release\station\Release\ev-charging-station.exe
station profiles in <folder>/profiles: ac-7-type2, ac-22-type2, dc-50-multi, dc-150-ccs2, dc-350-hpc
MCP tools in <folder>/mcp: get_station, list_station_profiles, list_stations, start_station, stop_station
```

On Linux, where the stations run as containers by default:

```text
EVC_STATION_RUNTIME=container (default)
EVC_CONTAINER_COMMAND=podman (default)
EVC_STATION_IMAGE=ev-charging-station:dev (default)
```

The log goes to the standard output in UTF-8, one line for each event: the
time in UTC, the level (`INFO` or `ERROR`) and the message. The first line
of every run names the version and the folder of the program, as above.

On Windows the service switches the console to UTF-8 while it runs, so
letters of any language show as they are, and puts the console's code page
back when it exits or is stopped with Ctrl+C.

| Exit code | Meaning |
|---|---|
| `0` | All went well; with `--check-config`, the settings, the station profiles and the MCP tools were read |
| `1` | An error while running, for example the port is taken |
| `2` | A settings error: a variable, an argument, a station profile or the description of an MCP tool is wrong; nothing was started |

A wrong setting or argument is an `ERROR` line in the log that says what is
wrong, and the program exits with code 2. A setting names the variable, the
value in quotes, as it was given, and the rule:

```text
2026-12-20T10:20:30Z ERROR EVC_PORT: "80800" is not a port (1-65535)
2026-12-20T10:20:30Z ERROR unknown argument "--unknown"; run ev-charging-service --help to see the arguments
```

More than one argument is refused the same way: "the program takes one
argument at a time". A missing token, a broken station profile and a
broken description of an MCP tool too; no message shows the token:

```text
2026-12-20T10:20:30Z ERROR EVC_ADMIN_TOKEN is not set; the service needs the administrator token
2026-12-20T10:20:30Z ERROR EVC_STATION_EXECUTABLE: "C:\nope\ev-charging-station.exe" is not a file; the stations run as processes and need the path of ev-charging-station.exe
2026-12-20T10:20:30Z ERROR station profile <folder>/profiles/ac-7-type2.json: connectors[0].max_power_kw: 0 is not above zero
2026-12-20T10:20:30Z ERROR MCP tool <folder>/mcp/get_station.json: inputSchema.properties.id.pattern: is required for a part of route.path
```

The service reads seven environment variables:

| Variable | Default | Meaning |
|---|---|---|
| `EVC_PORT` | `8080` | Port of the service: API, page, MCP, and the station connections; a whole number from 1 to 65535 |
| `EVC_ADMIN_TOKEN` | none, required | Token of the administrator, which every request to `/v1/` and to `/mcp` carries as `Authorization: Bearer <token>`; 1 or more of `A`-`Z`, `a`-`z`, `0`-`9` and `- . _ ~ + / =` |
| `EVC_MAX_STATIONS` | `20` | The most stations at the same time, a whole number from 1 to 1000. Every station in the list counts, whatever its state, until it leaves the list; one more answers `429 station_limit_reached`. The open connection of each station keeps one thread of the server, so the server may start one thread more for each station, on top of those it keeps for the other requests |
| `EVC_STATION_RUNTIME` | `process` on Windows, `container` elsewhere | How stations run: `process` (Windows only) or `container`, in lower case |
| `EVC_STATION_EXECUTABLE` | none; required for `process` | Path of `ev-charging-station.exe`, which must exist; a relative path is taken from the current folder. Not read for `container` |
| `EVC_CONTAINER_COMMAND` | `podman` | For `container`: the container tool, split on spaces into its words, each passed as it is, never through a shell: `docker`, `podman`, `sudo -n podman` |
| `EVC_STATION_IMAGE` | `ev-charging-station:dev` | For `container`: the image of the stations; `A`-`Z`, `a`-`z`, `0`-`9` and `. _ - / : @`, not starting with `-`. It is never pulled: it must be on the host |

The port is written in the digits 0-9 alone: no sign, no spaces around it,
no other letters; leading zeros are taken, `08080` is port 8080.

A variable that is not set takes its default. A variable set to an empty
value is an error, not the default (`EVC_PORT: "" is not a port (1-65535)`),
so a mistake in a script is not hidden. In PowerShell `$env:EVC_PORT = ""`
and in `cmd` `set EVC_PORT=` remove the variable, so there the default
follows; an empty value reaches the service when a program or a Linux shell
passes it (`EVC_PORT= ev-charging-service`).

The station profiles are the files `*.json` of the folder `profiles` next
to the program; the build copies them there from `station/profiles/`. The
fields and their rules are in
[station-simulator.md](station-simulator.md), "Station Profiles". The
MCP tools are the files `*.json` of the folder `mcp` next to the
program, copied from `mcp/`; their format is in
[mcp/README.md](../mcp/README.md).

The variables below are planned and come with the features that use them;
the service does not read them yet.

| Variable | Default | Meaning |
|---|---|---|
| `EVC_STATION_PORT` | same as `EVC_PORT` | Port where stations connect over WebSocket; a separate port moves the station connections off the port of the page |

## Smoke Check

With the service running, from another terminal:

```bash
curl -s -i http://localhost:8080/health
curl -s -i http://localhost:8080/nope
curl -s -o /dev/null -w "%{http_code}\n" http://localhost:8080/ui/
curl -s -o /dev/null -w "%{http_code} %{redirect_url}\n" http://localhost:8080/ui
curl --path-as-is -s -o /dev/null -w "%{http_code}\n" http://localhost:8080/ui/../CMakeLists.txt
curl -s -H "Authorization: Bearer dev-token" http://localhost:8080/v1/station-profiles
curl -s -o /dev/null -w "%{http_code}\n" http://localhost:8080/v1/station-profiles
```

The last two lines expect the service started with
`EVC_ADMIN_TOKEN=dev-token`: the first lists the five profiles, the second,
without the token, prints `401`.

On Windows, with `EVC_STATION_EXECUTABLE` set, start a station and follow
it:

```bash
curl -s -X POST -H "Authorization: Bearer dev-token" -H "Content-Type: application/json" \
  --data-binary @tests/data/start_station_kyiv.json http://localhost:8080/v1/stations
curl -s -H "Authorization: Bearer dev-token" http://localhost:8080/v1/stations
tasklist /FI "IMAGENAME eq ev-charging-station.exe"
```

The body is the file `tests/data/start_station_kyiv.json`: a station in
Kyiv with an address in Ukrainian and an emoji. A body with letters
outside ASCII is sent from a file with `--data-binary @<file>`, also from
PowerShell, whose command line can change such letters on their way to
`curl.exe`. The first command answers `202` with the new station,
`"state":"starting"`, at once; a second time with the same name it
answers `409` `station_name_taken`. Within 10 seconds the list shows the
station `online` with both connectors `available` and its `location`
with the address as it was sent, and `tasklist` shows one process. In
Git Bash write `tasklist //FI`.

Stop the station with its id from the answer of the `POST`:

```bash
curl -s -X DELETE -H "Authorization: Bearer dev-token" http://localhost:8080/v1/stations/st-7f3a
curl -s -o /dev/null -w "%{http_code}\n" -H "Authorization: Bearer dev-token" http://localhost:8080/v1/stations/st-7f3a
```

The `DELETE` answers `202` with `"state":"stopping"` at once; a second
one at once answers `409` `station_busy`, and one with an unknown id
`404` `station_not_found`. The station ends by itself when the service
closes its connection, so within about two seconds the `GET` prints
`404`, the station is gone from the list, and `tasklist` shows one
process fewer. After Ctrl+C or Ctrl+Break in the window of the service
the service stops every station the same way before it closes its port,
and no `ev-charging-station.exe` is left.

On Linux, with the station image built and the service started with
`EVC_STATION_RUNTIME=container` (the default there), the same `POST` starts
the container `evc-<id>` of the station, in the network `evc-stations`:

```bash
podman ps --filter label=ev-charging=1
podman logs evc-st-7f3a
```

The first shows one container `evc-st-xxxx`; the second, with the id of the
station, its log. The output of the container command for a station is in
`logs/stations/<id>.log` next to the service. `DELETE
/v1/stations/{id}` stops and removes the container of one station
(`stop -t 10`, then `rm`). When the service stops, it
stops and removes the containers of its stations; the network stays until
the cleanup of [deploy/README.md](../deploy/README.md) removes it.

In Windows PowerShell write `curl.exe`, and `NUL` instead of `/dev/null`:
there `curl` is another name of `Invoke-WebRequest`.

Expected for `/health`: status `200`, the headers
`Server: EVChargingLab/0.5.0` and
`Content-Type: application/json; charset=utf-8`, and the body
`{"status":"ok","version":"0.5.0"}`. A check that only needs to know that
the service is alive looks at `"status":"ok"`.

Expected for `/nope`: status `404`, the same `Server` header and the
error body
`{"error":{"code":"route_not_found","message":"No route for the path /nope."}}`.

Expected for the page: `200` for `/ui/`; `301 http://localhost:8080/ui/`
for `/ui`; `404` for `/ui/../CMakeLists.txt`, since a path that leaves
the folder of the page is refused (`--path-as-is` keeps curl from
removing the `..` itself). In a browser, `http://localhost:8080/ui/`
shows the top bar with the name and the version of the service, the field
of the administrator token and the menu Developer, whose Developer console
lists every request of the page in Traffic. Under the top bar, with the
token typed in its field, the administrator screen starts a station,
lists the stations and stops them.
