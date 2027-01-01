# tools

Helper scripts.

- `check.sh [--staged]` runs the mechanical checks: text is UTF-8 without a
  byte order mark with LF line ends (a `.ps1` file only ASCII), no line
  matches a pattern of `forbidden-words.txt` (copyright lines, author
  signatures, mentions of coding tools), every relative link of a Markdown
  file leads to an existing file, `git diff --check` finds nothing, and
  every key of `frontend/locales/en.json` is also in every other
  translation file of `frontend/locales/`. Without `--staged` it checks
  every file of the repository; with it, the lines the next commit adds,
  the links of every Markdown file and the keys of every translation file.
  `third_party/` and `frontend/vendor/`, the copies of other projects, are
  skipped. Each failure is printed as
  `file:line: what is wrong`, and the result is written to
  `out/runs/<date>_check/check.log` (`check-staged.log` for `--staged`).
  Exit code 0 when nothing failed, 1 when a check failed.
- `service-start.sh` starts the service of the preset
  `windows-vs2019-release` in the background, on Windows in Git Bash, and
  returns once it answered `{"status":"ok"}` on `/health`, at most 10
  seconds later. The settings come from the environment; the port is
  `EVC_PORT`, 8080 when it is not set, and `EVC_STATION_EXECUTABLE`, when
  it is not set, becomes the `ev-charging-station.exe` of the same build. It reads the settings with
  `--check-config` first, refuses to start a second service while the one
  it started still runs, and when another program listens on the port it
  names that program and its process id and starts nothing. The process id
  is kept in `out/service.state`; the files of the run (`command.txt`,
  `settings.txt` without secrets, `service.log`, `start.txt`) go to
  `out/runs/<date>_run/`, whose name is the last line printed. Exit codes:
  0 runs, 1 did not answer (stopped again), 2 settings refused, 3 not
  built, 4 port taken, 5 already running, 6 not Windows.
- `service-stop.sh` stops the service that `service-start.sh` started, and
  only that process: the id of `out/service.state`, after a check that it
  still runs the program of the service. It sends Ctrl+Break, the stop a
  person makes, and waits while the service stops its stations, up to 10
  seconds each, and writes lines to its log; it ends the process by force
  only when it is still there 15 seconds after the last line of its log.
  It then checks that the port is free and writes
  `stop.txt` to the folder of the run. Exit code 0 when the service is
  stopped and the port is free, or nothing was running.
- `service-windows.ps1` is the Windows part of both: it starts the service
  in a hidden console of its own, so its switch to UTF-8 never changes the
  code page of the caller's console, and sends Ctrl+Break to that console,
  which works even when Ctrl+C is turned off for the processes of the
  caller. The two scripts above call it; it is not run by hand.
- `linux-check.sh probe|run|clean` builds and tests the working tree on a
  Linux test host over SSH, the way the Linux job of GitHub Actions does:
  an `ubuntu:24.04` container with GCC 13, CMake, Ninja and the preset
  `linux-release`. The host is `EVC_TEST_HOST`, an ssh destination.
  `probe` only reads the host; `run` copies the files git knows, builds
  with `-k 0` (every compiler error in one run) and runs `ctest`, and a
  later `run` builds only the changed files; `clean` removes all the check
  put on the host and lists what is left. Everything on the host stays in
  `~/ev-charging/gcc-check`, with no root and no installed package. The
  files of each command go to `out/runs/<date>_linux-<command>/`
  (`errors.txt` holds the compiler errors, each once). Exit codes: 0 done
  (`run`: built and all tests passed), 1 the build or a test failed, or
  `clean` found something left, 2 no `EVC_TEST_HOST` or an unknown
  command, 3 SSH failed or the image could not be prepared.
- `git-hooks/` holds the git hook `pre-commit.sh`: it stops a commit with
  a secret and then runs `check.sh --staged`. Git does not install hooks
  from a repository, so it is copied to `.git/hooks/` after a clone:

  ```sh
  cp tools/git-hooks/pre-commit.sh .git/hooks/pre-commit
  ```

  All worktrees of a clone share one hooks folder; the hook runs the script
  of the worktree that commits and skips it when that branch does not hold
  it yet.
