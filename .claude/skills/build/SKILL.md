---
name: build
description: Build and test EV Charging Lab on Windows with Visual Studio 2019 through the CMake preset windows-vs2019-release - configure, build, run ctest, save the result and the full log in out/runs/<date>_build/ and answer in a few lines - built or not, the first error with its file and line, how many tests passed. Use when the owner asks to build or to rebuild the project, for example "build the project", "build and test", "собери", "собери проект", "пересобери", "собери с нуля". Not for starting the service.
---

# Build: build and test the project

The skill builds the project and runs its tests with three commands of the
CMake presets, keeps what they printed in one folder of `out/runs/` and
tells the owner the result in a few lines. It changes no code: a failed
build is reported, not fixed, unless the owner asks for a fix.

## Rules

- Only Windows and Visual Studio 2019, with the preset
  `windows-vs2019-release`. The preset picks the generator (Visual Studio 16
  2019, x64, Release) and the build folder
  `out/build/windows-vs2019-release/`. Do not look for a compiler or set one
  by hand.
- A warning is an error. The project's code is built with `/W4 /WX`, so a
  warning stops the build. A build that printed a warning is never called a
  success, even when its exit code is 0.
- A clean build (the build folder removed first) only when the compiler or
  the preset changed (`CMakePresets.json` is newer than the last configure),
  or when the owner asks for it ("собери с нуля", "clean build"). A changed
  `CMakeLists.txt` or `*.cmake` file needs none: the build configures again
  by itself. Otherwise the build reuses the build folder.
- All commands run in Git Bash from the root of the repository (the working
  folder). The shell keeps no variables between two calls, so every call
  names the folder of the result in full.
- A clean build takes a few minutes: give the build call a timeout of
  10 minutes (600000 ms).

## Steps

### 1. Decide: clean build or not

The compiler and the preset are set in `CMakePresets.json`. Check whether
it is newer than the cache of the last configure:

```bash
cache=out/build/windows-vs2019-release/CMakeCache.txt
test -f "$cache" || echo "no build folder yet"
test -f "$cache" && find . \( -path ./out -o -path ./.git \) -prune -o \
  -name CMakePresets.json \
  -newer "$cache" -print
```

- `CMakePresets.json` listed, or the owner asked for a clean build: clean build.
- Nothing listed: build in the existing folder.
- No build folder yet: the configure step makes it; that build is clean
  anyway.

### 2. Configure, build and test

One call runs the three steps in order and stops at the first one that
fails. Every step appends its command and its output to `build.log`, and a
line `<step> <exit code> <seconds>` to `steps.txt`, both in the folder of
the result. For a clean build set `CLEAN=yes` in the first line; otherwise
leave `CLEAN=no`.

```bash
CLEAN=no
umask 077
RUN="out/runs/$(date +%Y-%m-%d_%H%M%S)_build"
mkdir -p "$RUN"
# step <name> <command...>: run one step, keep its output and its exit code.
step() {
  name=$1; shift
  echo "== $name: $*" >> "$RUN/build.log"
  start=$(date +%s)
  "$@" >> "$RUN/build.log" 2>&1
  code=$?
  echo "$name $code $(( $(date +%s) - start ))" >> "$RUN/steps.txt"
  return $code
}
echo "clean $CLEAN" > "$RUN/steps.txt"
if [ "$CLEAN" = yes ]; then rm -rf out/build/windows-vs2019-release; fi
step configure cmake --preset windows-vs2019-release &&
step build cmake --build --preset windows-vs2019-release &&
step test ctest --preset windows-vs2019-release
echo "$RUN"
cat "$RUN/steps.txt"
```

The last two lines print the folder of the result and the steps that ran.

### 3. Read the result from the log

Put the folder printed by step 2 in the first line:

```bash
RUN=out/runs/<folder printed by step 2>
# Errors of CMake, the compiler, the linker and MSBuild; C2220 only says
# that a warning stopped the build, so it is not counted as an error.
grep -E '^CMake Error|: (fatal )?error [A-Z]+[0-9]+:' "$RUN/build.log" \
  | grep -v ' error C2220:' | sort -u > "$RUN/errors.txt"
grep -E '^CMake Warning|: warning [A-Z]+[0-9]+:' "$RUN/build.log" \
  | sort -u > "$RUN/warnings.txt"
wc -l < "$RUN/errors.txt"; wc -l < "$RUN/warnings.txt"
# The first problem in the order of the log: an error or a warning.
grep -E '^CMake (Error|Warning)|: (fatal )?(error|warning) [A-Z]+[0-9]+:' \
  "$RUN/build.log" | grep -v ' error C2220:' | head -n 1
# The result of ctest, when the tests ran.
grep -E 'tests passed|The following tests FAILED' -A 20 "$RUN/build.log" \
  | grep -E 'tests passed|Failed|\*\*\*'
```

How to read it:

- An error or a warning of the compiler looks like
  `<path>(<line>,<column>): error C2065: <message> [<project>]`. Give the
  file relative to the root of the repository, the line and the message;
  leave out the project in brackets.
- A CMake error starts with `CMake Error at <file>:<line>`; its message is
  on the next lines of the log.
- The tests passed when `ctest` printed `100% tests passed, 0 tests failed
  out of N`. Otherwise the log names each failed test after `The following
  tests FAILED:`.
- A step failed with no line found: read the last 30 lines of that step in
  `build.log` (for example `cmake` not found, or the build folder locked by
  a running program) and report the first line that says what went wrong.

The build is **built** only when every step that ran has exit code 0, the
test step ran, and there are no errors and no warnings. Otherwise it is
**not built**.

### 4. Write the summary

Write `summary.md` in the folder of the result with the Write tool:

```markdown
# Build <date and time of the folder>

Result: built | not built
Preset: windows-vs2019-release
Clean build: yes (<"the preset changed", or "asked by the owner",
or "no build folder yet">) | no

| Step | Command | Exit code | Seconds |
|---|---|---|---|
| configure | cmake --preset windows-vs2019-release | 0 | 12 |
| build | cmake --build --preset windows-vs2019-release | 0 | 95 |
| test | ctest --preset windows-vs2019-release | 0 | 2 |

Warnings: <number>
Errors: <number>
First error: <file>(<line>): <code>: <message> | none
Tests: <passed> of <total> passed | not run (<the step that failed>)
Failed tests: <names> | none

Full log: build.log. Errors: errors.txt. Warnings: warnings.txt.
```

A step that did not run is left out of the table.

### 5. Answer the owner

Two or three lines, nothing else:

- built: `Built: 0 warnings, tests 3 of 3 passed.` and the folder,
  `out/runs/<date>_build/`;
- not built: `Not built: <file>(<line>): <code>: <message>.`, the numbers
  of errors and warnings, and the folder;
- built, but tests failed: `Built, tests 2 of 3 passed; failed: <names>.`
  and the folder.

## Linux

The preset `linux-release` (GCC and Ninja) is built on the Linux test host
by the skill [linux-check](../linux-check/SKILL.md).
