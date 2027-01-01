# AGENTS.md

Instructions for coding assistants in this repository: a C++17 service that
simulates a network of electric-vehicle charging stations. Development and
every check run on Windows, where each station is a process. The service is
deployed on a Linux host, where each station is a container; that host is
checked separately, with the owner's permission. The overview for people is
in [README.md](README.md).

> **Status:** what is built is in [docs/roadmap.md](docs/roadmap.md),
> "Current Baseline".

## Build on Windows

Visual Studio 2019 and CMake 3.20 or newer; the commands run in PowerShell
from the repository root ([docs/build-and-run.md](docs/build-and-run.md)):

```powershell
cmake --preset windows-vs2019-release
cmake --build --preset windows-vs2019-release
ctest --preset windows-vs2019-release
```

Visual Studio 2019 is the studio of development and of every local check.
GitHub Actions builds with Visual Studio 2022 (preset
`windows-vs2022-release`), so the code must build without warnings on both.

The skill [build](.claude/skills/build/SKILL.md) runs these commands when
the owner asks to build ("build the project", «собери»), keeps the result
and the full log in `out/runs/<date>_build/` and answers in a few lines:
built or not, the first error with its file and line, how many tests
passed.

## Build on Linux

GCC 11 or newer, CMake 3.20 or newer, Ninja. Any distribution: the code must
not depend on one.

```bash
cmake --preset linux-release
cmake --build --preset linux-release
ctest --preset linux-release
```

GCC refuses code that Visual Studio lets through, so a change of C++ code
is checked on Linux before a push. The skill
[linux-check](.claude/skills/linux-check/SKILL.md) does it when the owner
asks ("build on the target machine", «собери на целевой машине»): it runs
[tools/linux-check.sh](tools/linux-check.sh) over SSH, with the host from
`EVC_TEST_HOST`, in an `ubuntu:24.04` container with GCC 13 as GitHub
Actions, reports every compiler error and the tests, and at the end removes
all it put on the host.

## Run

```bash
out/build/linux-release/src/ev-charging-service --check-config
out/build/linux-release/src/ev-charging-service
curl -s http://localhost:8080/health
```

`--check-config` returns 0 when the settings were read and 2 on a settings
error; 1 is an error while running, such as a port that is taken. The
settings are in "Run" of [docs/build-and-run.md](docs/build-and-run.md).

The skill [run](.claude/skills/run/SKILL.md) runs and checks the service on
Windows when the owner asks ("run the service", «запусти сервис»): it
builds the program when it is missing or older than its sources, starts it
with `tools/service-start.sh`, shows the body of `/health`, the status code
of `/ui/` and the first lines of the log, stops it with
`tools/service-stop.sh` and keeps the result in `out/runs/<date>_run/`.
When the port is taken it names the program that holds it and stops
without touching it. Agents start and stop the service with the same two
scripts.

The service is also an MCP server, at `POST /mcp` of the same port: its
tools list, start and stop stations ([mcp/README.md](mcp/README.md)).
[.mcp.json](.mcp.json) connects Claude Code started in this folder to it as
the server `ev-charging`; Claude Code must have `EVC_ADMIN_TOKEN` in its
environment, the same token as the service, and asks once to allow the
server.

## Tests

While working, run only the tests of the part being changed: pick them with
`ctest --preset windows-vs2019-release -R <name>`, or start the test program
directly with `--gtest_filter`. The task ends with a build without errors or
warnings and all tests passing (`ctest`); the build reuses its build folder,
and starts from scratch only when the compiler or the preset changed.
What to build and test for a given change is "What a change needs" in
[docs/change-checklist.md](docs/change-checklist.md); documents alone need no
build.

## Gotchas

- On Windows, stations run as local processes
  (`EVC_STATION_RUNTIME=process`); the container runtime is for Linux.
- Code and scripts work with both Docker and Podman (also its `docker`
  emulation).
- Scripts set `umask 077` first, whatever the umask of the host.
- Everything the project puts on a host lives in `~/ev-charging` and carries
  the label `ev-charging=1` ([deploy/README.md](deploy/README.md)).
- `out/` holds the build trees and the logs of test runs (`out/runs/`), and
  is not in git.
- `docs/tasks/` holds the plan, the phases and the task cards the project
  was built from by AI agents, and `docs/results/main/` the results of that run:
  tasks, time and tokens. The cards are in Russian, as they were written,
  and keep their task numbers: the rules on English and on references do
  not apply to `docs/tasks/`.

## Code Rules the Compiler Does Not Check

The rules are split by kind of file in [.claude/rules/](.claude/rules/):
`general.md` and `commits.md` always, `cpp.md` for C++ and CMake files,
`docs.md` for Markdown, `shell.md` for shell scripts. The coding assistant
loads each file when it works with the files it names. The short list:

- Code, comments and commits follow [docs/CODING_STYLE.md](docs/CODING_STYLE.md).
- Everything in this repository is in English.
- No copyright lines, no author signatures, no mention of the tools used to
  write the code.
- Readability comes first: a reader who does not know the project
  understands each file from the file itself. Code is well documented.
- Comments explain on the spot and refer to nothing that can change or
  disappear: no document names, no section or task numbers, no commit
  hashes.
- A commit is written for its reviewer: one action, mechanical apart from
  manual, a move apart from a change, small; a single commit need not build
  on its own, the task ends with a build without errors or warnings and all tests passing
  ([docs/CODING_STYLE.md](docs/CODING_STYLE.md), Commits).
- Text is never assumed to be ASCII: UTF-8 in every text file and inside the
  program, UTF-16 only at the Windows boundary; limits that people see count
  characters (code points), a limit in bytes says so
  ([docs/CODING_STYLE.md](docs/CODING_STYLE.md), Text and Encoding).
- Headers use `.h`, never `.hpp`. A new file is added to its `CMakeLists.txt`.
- Modules depend one way ([src/README.md](src/README.md)).

## Commits

```text
<What the commit does, in one short line>

<Description: what the commit changes, where, and why, in plain sentences.>
```

In English. The first line is short and says what the commit does:
`Add the route GET /health`, `CI: build and test on Linux`. The description
follows when the first line is not enough. No hashes and no section
numbers; the files the commit changes may be named, other documents are not
referred to.

The pre-commit hook [tools/git-hooks/pre-commit.sh](tools/git-hooks/pre-commit.sh)
stops a commit when a staged file it changes holds what looks like a secret,
or when it adds a file such as `.env`, `*.pem` or `settings.local.json`; then
it runs the mechanical checks of [tools/check.sh](tools/check.sh) (encoding,
forbidden words, links, white space) on the staged files. Git does not
install hooks from a repository, so after every clone copy it once from the
repository root: `cp tools/git-hooks/pre-commit.sh .git/hooks/pre-commit`.
Never commit with `--no-verify`.

The assistant hook [.claude/hooks/format-cpp.sh](.claude/hooks/format-cpp.sh)
formats every `.cpp` and `.h` file it writes with clang-format and
[.clang-format](.clang-format). clang-format comes from `EVC_CLANG_FORMAT`,
from PATH or from the Visual Studio 2019 install that `vswhere` finds;
without it the file stays as written.

## Assistant Boundaries

Always:

- Put a working product first. Tools, documents and rules serve the product
  and make the way to it simpler; they add no barriers. Do not add documents,
  steps or kinds of things that the work does not need.
- Use the common words of software development: phase, feature, epic,
  specification, task, acceptance criteria, commit. Do not invent terms; when
  a term is needed, say what it means and why it is used.
- In reports and messages, say what is done, where and why, not a short label
  for it. Name the exact file, folder and branch. Write the content, not a
  reference to a section or item number. Be short: answer what was asked,
  give the direct answer first, do not explain the basics.
- Go through [docs/change-checklist.md](docs/change-checklist.md) before
  calling a task done, and say what was not verified.
- Agents of this project, in `.claude/agents/`, help only in debugging and
  are called when needed: `ocpp-expert` for OCPP messages,
  `frontend-reviewer` for the web page. The service does not use them.

  The mechanical checks (links, encoding, forbidden words) belong to
  `tools/check.sh` and the pre-commit hook.
- Describe behaviour from the code or from a run, not from memory.
- Keep temporary files out of the repository.

Ask first:

- Adding a dependency.

Never:

- Secrets or tokens in git or in logs.
- Touching what other services own on a shared host.

## Where to Look Next

| You want to | Read |
| --- | --- |
| Understand components, lifecycle and request paths | [docs/architecture.md](docs/architecture.md) |
| Change a route or a body | [docs/api.md](docs/api.md) |
| Work on the station container | [docs/station-simulator.md](docs/station-simulator.md) |
| Check security controls | [docs/security.md](docs/security.md) |
| Deploy to the target host | [deploy/README.md](deploy/README.md) |
| Start a new feature | the phase and its task ([docs/tasks/](docs/tasks/plan.md)); the behaviour of the product is described in [docs/](docs/README.md). Specifications ([specs/README.md](specs/README.md), the skill [spec](.claude/skills/spec/SKILL.md), [the constitution](.specify/memory/constitution.md)) are kept for a later trial and are not used now |
| Find any other document | [docs/README.md](docs/README.md) |

## Source-of-Truth Order

The code, the tests and their output come first, then the API contract, then
the documents; where they disagree, the document is corrected.
