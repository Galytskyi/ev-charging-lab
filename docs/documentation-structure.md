# Documentation Structure

The detailed map of the project documents: what each file holds and when it
is updated. The short list is in [README.md](README.md).

## Folder Tree

```text
ev-charging-lab/
|
+-- README.md                 overview for people: what it is, build, run
+-- AGENTS.md                 build, test and run commands, code rules
+-- CLAUDE.md                 a short note: read AGENTS.md
+-- CMakeLists.txt            the CMake project
+-- CMakePresets.json         build presets for Linux and Windows
+-- .gitignore                build trees, secrets, local settings
|
+-- .claude/                  agents, skills and hooks of the coding assistant
|
+-- .specify/
|   +-- memory/
|       +-- constitution.md   the project principles
|
+-- specs/                    one folder per feature: spec.md
|
+-- docs/
|   +-- README.md             short map of the documents
|   +-- architecture.md       components, station lifecycle, request paths
|   +-- api.md                routes, bodies, errors, MCP tools
|   +-- station-simulator.md  station container, messages, timeouts
|   +-- security.md           roles and security controls
|   +-- ui.md                 screens by role, map, developer console
|   +-- build-and-run.md      build, run, smoke check
|   +-- change-checklist.md   steps before a commit
|   +-- roadmap.md            current baseline and next steps
|   +-- CODING_STYLE.md       code, comment and commit rules
|   +-- documentation-structure.md   this map
|   +-- tasks/                the plan, phases, task cards
|   +-- results/main/         results of the run: tasks, time, tokens
|
+-- src/                      C++ service: domain, application, http,
|                             infrastructure, composition; a README.md
|                             in each module
+-- frontend/                 web pages
+-- station/                  station simulator, runs in every container
+-- docker/                   Dockerfiles of the service and the station
+-- mcp/                      MCP tool descriptions
+-- api/                      OpenAPI contract
+-- tests/                    automated tests and their data
+-- cmake/                    CMake helpers, third-party wrappers
+-- ci/                       build scripts for Linux and Windows
+-- deploy/                   deployment to a Linux host
+-- tools/                    helper scripts, git hooks
```

Every folder has a `README.md` with its purpose.

## Documents

| File | Holds | Updated when |
|---|---|---|
| `README.md` (root) | What the project is, how to build and run it | Build, run or purpose changes |
| `AGENTS.md` (root) | Build, test and run commands, code rules, limits for the coding assistant | A command or a rule changes |
| `CHANGELOG.md` (root) | What each version added, changed and fixed | A change is made or a version is released |
| `CLAUDE.md` (root) | A short note that points to `AGENTS.md`, so the rules live in one place | Does not change |
| [README.md](README.md) | Short map of the documents | A document is added or removed |
| [architecture.md](architecture.md) | Modules, dependencies, lifecycle, request paths, open decisions | A module, a dependency or a path changes |
| [api.md](api.md) | Routes, bodies, error codes, MCP tools | A route, a body or an error changes |
| [station-simulator.md](station-simulator.md) | Station container, settings, messages, timeouts | The station image or its protocol changes |
| [security.md](security.md) | Roles and controls with their status | A control is added or implemented |
| [ui.md](ui.md) | Screens by role, the map, the developer console, frontend files | A screen or a frontend file changes |
| [build-and-run.md](build-and-run.md) | Requirements, build, settings, smoke check | A command or a setting changes |
| [change-checklist.md](change-checklist.md) | Steps before a commit | A step is added or removed |
| [roadmap.md](roadmap.md) | What is built and what comes next | A step is finished or the plan changes |
| [CODING_STYLE.md](CODING_STYLE.md) | Code, comment and commit rules | A rule changes |
| [versioning.md](versioning.md) | Versions of the product, interfaces, files and data | A versioned part is added or its rule changes |
| [tasks/](tasks/plan.md) | The plan, the phases and the task cards the project was built from by AI agents, in Russian | Does not change |
| [results/main/](results/main/phases.md) | The results of the run: tasks, time and tokens | A run ends |

## Constitution and Feature Specifications

A constitution with the project principles and one specification folder
per feature. They are kept for a later, separate trial of spec-driven
development and are not used now: features are planned as phases and tasks,
and the behaviour of the product is described in `docs/`.

| File | Holds | Updated when |
|---|---|---|
| [`.specify/memory/constitution.md`](../.specify/memory/constitution.md) | The durable principles every change follows, each with how it is checked | A principle is added or changed, in a change of its own |
| [`specs/README.md`](../specs/README.md) | The folder layout of a feature, how a spec is written, the list of features | A feature folder is added or its status changes |
| `specs/NNN-name/` | `spec.md` and, when needed, `contracts/` of one feature | The feature changes |

A spec is written by the skill [spec](../.claude/skills/spec/SKILL.md).

## Source of Truth

The code, the tests and their output come first, then [api.md](api.md), then
the other documents. Where they disagree, the document is corrected.
