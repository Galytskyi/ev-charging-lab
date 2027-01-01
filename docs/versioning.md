# Versioning

Everything that another part, another program or a person depends on has a
version: the service itself, its interfaces, the formats of its files and its
data. A version tells the reader what they have in front of them and whether
it still fits what they have on their side.

> **Status:** the version of the product is built: it is written in the
> root `CMakeLists.txt` and reaches `GET /health`, the `Server` header,
> `--version` and the page at `/ui/`. The rest is design; the rules below
> apply from the first line of code, and each item says where the version
> lives once it is built.

## The Version of the Product

The service, the station simulator and the web pages are one product with one
version. It follows Semantic Versioning, `MAJOR.MINOR.PATCH`:

| Part | Grows when | Example |
|---|---|---|
| `MAJOR` | an interface changes in a way that breaks its users; `1` when the first full version works end to end | `1.0.0` |
| `MINOR` | a new feature works; every checkpoint at the end of a phase | `0.1.0` → `0.2.0` |
| `PATCH` | an error is fixed, nothing new is added | `0.2.0` → `0.2.1` |

Before the first full version the product stays at `0.x.y`: `0.1.0` is the
service skeleton, and each next phase raises `MINOR`.

### One Source

The version is written in one place only, the root `CMakeLists.txt`:

```cmake
project(ev_charging_lab VERSION 0.5.0 LANGUAGES CXX)
```

CMake passes it to the code as a compile definition; the build stops with an
error when it is missing, and a test checks that the service reports the same
number. No other file holds the number by hand. From there it reaches:

| Where | How it is shown |
|---|---|
| The service | `GET /health` answers `{"status":"ok","version":"0.1.0"}`; `GET /` names the service, its version, the API version and the station image; the `Server` header of every answer is `EVChargingLab/0.1.0`; `ev-charging-service --version` prints `ev-charging-service 0.1.0` |
| The station simulator | `--version`; the `firmwareVersion` field of its BootNotification |
| The station image | the tag `ev-charging-station:0.1.0`; `ev-charging-station:dev` stays for local builds |
| The MCP server | the server version it reports when a client connects |
| The web pages | the footer and the developer console (Servers) |
| Git | the tag `v0.1.0` on the commit of the release |
| `CHANGELOG.md` | a section per version: what was added, changed, fixed |

### Build Number

A build that is not a release carries a build number made of the version, the
time of the build and the short commit: `0.1.0-20261220T1015Z-1a2b3c4`. It names
build results and logs, so two builds of the same version never mix. The
release itself carries the plain version.

## Versions of the Interfaces

An interface has its own version, separate from the product. It changes only
when a change would break the other side.

| Interface | Where its version lives | Rule |
|---|---|---|
| HTTP API | the path `/v1/...` and the contract version in `api/openapi.json` (`info.version`, `1.0.0`) | The contract version is separate from the product version; its `MAJOR` always equals the number in the path. A new field or a new route keeps `v1` and raises `MINOR` of the contract. From `1.0.0` of the product on, a removed or renamed field, a changed meaning or type, a new required field is a new version `/v2/...`; `/v1/` keeps working until its users have moved. Before `1.0.0`, as Semantic Versioning allows for `0.y.z`, such a change may be made in `/v1/` itself: it comes with a new `MINOR` of the product and is listed under "Changed" in `CHANGELOG.md`, so a user of the last version sees what to change. `/health`, `/ui` and `/mcp` have no version in the path |
| OCPP between a station and the service | the WebSocket subprotocol: `ocpp1.6` or `ocpp2.0.1` | The station offers its protocol version from its profile; the service accepts the versions it supports and refuses the others. Both versions are read into the same station events |
| MCP tools | the server version and the description of each tool | A new tool or a new optional argument keeps the tools compatible; a removed tool or argument, or a changed result, raises `MAJOR` of the product and is written in `CHANGELOG.md` |
| Environment variables (`EVC_*`) | `CHANGELOG.md` and [build-and-run.md](build-and-run.md) | A variable is not renamed or removed silently: the old name keeps working for one `MINOR` version and the log warns about it |

## Versions of Files and Data

| What | Where its version lives | Rule |
|---|---|---|
| Station profiles (`station/profiles/*.json`) | the field `"schema_version": 1` in every profile | The service reads the versions it knows and refuses a profile with an unknown version with a clear message. A new optional field keeps the version; a removed or changed field raises it |
| Translations (`frontend/locales/*.json`) | the field `"schema_version": 1` | The same rule as profiles |
| MCP tool descriptions (`mcp/*.json`) | the field `"schema_version": 1` in every tool file | The same rule as profiles: a file of another version stops the service at its start with a settings error, code 2. A new optional field, such as `success_note`, keeps the version; a removed or changed field raises it |
| The database (when PostgreSQL is added) | numbered migrations: `0001_create_stations.sql`, `0002_...` | A migration is never changed after it is committed; a change is a new migration. The database records the last applied number |
| Third-party libraries | exact versions in the CMake dependencies and in [README.md](../README.md) | A library is updated in a change of its own |
| The constitution | its own `Version` line | Semantic Versioning, as written at its end |

## What a Change Does to the Versions

| The change | What to do |
|---|---|
| A new feature works, a phase is finished | raise `MINOR` in `CMakeLists.txt`, add a section to `CHANGELOG.md`, tag the commit |
| An error is fixed in a released version | raise `PATCH`, a line in `CHANGELOG.md`, tag the commit |
| An interface changes in a breaking way | a new version of that interface (`/v2/`, a new `schema_version`), a line in `CHANGELOG.md`; before `1.0.0` a change of `/v1/` may stay in `/v1/`, with a line under "Changed" in `CHANGELOG.md` |
| Anything else | no version change; the work is listed in `CHANGELOG.md` under "Unreleased" |

A version is raised and a tag is set only with the owner's word, as every
commit.
