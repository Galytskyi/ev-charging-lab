---
name: linux-check
description: Build and test EV Charging Lab on the Linux test host before a push, the way the Linux job of GitHub Actions does - an ubuntu:24.04 container with GCC 13 and the preset linux-release - through tools/linux-check.sh over SSH, with the host from EVC_TEST_HOST; report every compiler error with its file and line and how many tests passed, run again after fixes, and at the end remove all the check put on the host. Use when the owner asks to build or to check on Linux or on the test host, for example "build on the target machine", "check it on Linux", "собери на целевой машине", "проверь под Linux", "прогони на Linux". Not for deploying the service and not for the Windows build (the skill build).
---

# Linux check: build and test on the Linux test host

GitHub Actions builds the project on Linux with GCC 13, which refuses code
that Visual Studio lets through (missing field initializers, dangling
references, a function used only under `#ifdef _WIN32`), and the tests of
the Linux branches never run on Windows. This skill finds those problems on
the test host before a push. It runs `tools/linux-check.sh`, which says in
its first comment what each command does and where it keeps its files.

## Rules

- The host is `EVC_TEST_HOST` (an ssh destination: host, user@host or a
  name of `~/.ssh/config`). Never write its address into the repository.
  When it is not set, the script stops with exit code 2: tell the owner to
  set it in the environment of the coding assistant, as `EVC_ADMIN_TOKEN`.
- The owner's request is the permission to use the host for this check.
  The script changes nothing outside `~/ev-charging/gcc-check` (and
  `~/ev-charging`, only when it made it): no root, no sudo, no package
  installed on the host, no service started, no port taken. Do not run
  other commands on the host beyond the three of the script.
- Other services of the host are not touched. The build runs with
  `nice -n 19` and two jobs.
- The folder lives for the whole check: `run` as many times as the fixes
  need, `clean` once at the end. A later `run` copies the working tree
  again and builds only the changed files.
- The first `run` takes about 6 minutes (the image, then the whole build);
  a later one takes from under a minute to a few. Run it in the background
  and keep the input open.
- A warning is an error: the build has `-Wall -Wextra -Werror`.

## Steps

### 1. Look at the host

```bash
bash tools/linux-check.sh probe
```

It only reads. Report in one line what matters: the system, the load, the
free space. Podman is needed; GCC and CMake of the host are not (the
container has its own). When "folder of the check: there", an earlier
check was not cleaned: its build is reused by `run`.

### 2. Build and test

```bash
bash tools/linux-check.sh run
```

Exit code 0: built without errors and warnings, and all tests passed.
1: the build or a test failed. 3: SSH failed, or the image could not be
prepared (the log names the step: pull, apt-get, commit).

The last line is the folder of the run, `out/runs/<date>_linux-run/`:

- `errors.txt`: every error and warning of GCC once, as
  `<file>:<line>:<column>: error: <message> [-W<option>]`, the file
  relative to the repository. Group them by file and by option for the
  owner.
- `run.log`: all the host printed. A failed test is listed after
  `The following tests FAILED:`; its gtest output (`Failure`, `Expected
  equality`) is above it in the log.

### 3. Fix and run again

Only when the owner asked for a fix. Fix the code in the working tree,
build on Windows too (the skill build; the change must build on both), and
repeat step 2 until it exits with 0.

### 4. Clean the host

At the end of the check, also when it failed and the owner stops:

```bash
bash tools/linux-check.sh clean
```

Exit code 0: nothing is left. 1: a `LEFT:` line names what is left; report
it. `CHANGED:` lines list files of the home folder changed since the first
run; they are for the owner to look at, not to remove (the owner may have
worked on the host at the same time).

### 5. Answer the owner

A few lines:

- built: `Linux: built, 0 warnings, tests 378 of 378 passed.` and the folder;
- not built: the number of errors, grouped as `<file>: <count> <option>`,
  and the folder;
- built, tests failed: the names of the failed tests and, for each, the
  line of the test that failed and why;
- after clean: what was removed, and any `LEFT:` or `CHANGED:` line.
