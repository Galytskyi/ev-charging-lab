---
name: run
description: Run and check the EV Charging Lab service on Windows - build it when the program is missing or older than the sources, start it in the background with the settings of the environment through tools/service-start.sh, wait for /health, show the body of /health, the status code of /ui/ and the first lines of the log, stop it through tools/service-stop.sh and keep the result in out/runs/<date>_run/. When the port is taken, say which program holds it and stop without touching it. Use when the owner asks to run or to try the service, for example "run the service", "start the service and check it", "запусти сервис", "проверь, что сервис работает". Not for building alone and not for the Linux host.
---

# Run: start the service, check it and stop it

The skill starts the service, checks that it answers, shows the answers
and stops it again, so that the owner gets the result in a few lines and
the machine is left as it was. It changes no code: a service that does not
answer is reported, not fixed, unless the owner asks for a fix.

## Rules

- Only Windows, in Git Bash from the root of the repository (the working
  folder), with the program of the preset `windows-vs2019-release`:
  `out/build/windows-vs2019-release/src/Release/ev-charging-service.exe`.
- The service is started and stopped only by the two scripts of `tools/`;
  the skill writes no start or stop of its own:
  - `bash tools/service-start.sh` starts it in the background, in a hidden
    console of its own, on the port `EVC_PORT` (8080 when it is not set),
    and returns once `/health` answered, at most 10 seconds later;
  - `bash tools/service-stop.sh` stops the process that the start
    script started, by its process id, and nothing else.
- Never end a process by its name (`taskkill /IM`, `Stop-Process -Name`,
  `pkill`), and never a process that holds the port but was not started by
  `tools/service-start.sh`: it belongs to someone else.
- The settings come from the environment. Set none, unless the owner names
  one ("on port 9000": `EVC_PORT=9000` before the start command). The one
  exception is `EVC_ADMIN_TOKEN`, which the service requires: when the
  environment has none, give a token for this run alone,
  `EVC_ADMIN_TOKEN=dev-token` before the start command, and never write
  the value of a token from the environment into an answer or a file.
- The shell keeps no variables between two calls: every call names the
  folder of the run in full.
- Every started service is stopped before the answer, even when a check
  failed.

## Steps

### 1. Build when needed

The program is built again when it is missing or when a file it is made
from is newer than it:

```bash
exe=out/build/windows-vs2019-release/src/Release/ev-charging-service.exe
test -f "$exe" || echo "no program yet"
test -f "$exe" && find src frontend cmake third_party CMakeLists.txt \
  CMakePresets.json -type f -newer "$exe" -print | head -n 5
```

- "no program yet", or a file listed: follow the skill `build`
  (`.claude/skills/build/SKILL.md`) and keep its folder of the result. Not
  built: stop here and answer with its result; there is nothing to run.
  Built: go on, without checking the times again (a build may leave the
  program as it was when nothing in it changed).
- Nothing listed: go on without a build.

### 2. Start

```bash
bash tools/service-start.sh; echo "exit code $?"
```

Run it in the foreground, with a timeout of 1 minute (60000 ms): it
returns as soon as the service answered, and the service goes on running
in its own console. The last line of the output is the folder of the run,
`out/runs/<date>_run/`; put it into the next calls. The exit code says what
happened:

| Exit code | Meaning | What to do |
|---|---|---|
| 0 | The service runs and answered `{"status":"ok"}` on `/health` | Go on to step 3 |
| 1 | It did not answer within 10 seconds or ended; the script has stopped it and printed the end of its log | Step 5, then answer with the log lines |
| 2 | `--check-config` refused the settings; nothing started | Step 5, then answer with the `ERROR` line |
| 3 | The program is not built | Go back to step 1 |
| 4 | Another program listens on the port; nothing started | Step 5, then answer with the lines that name the program and its process id. Do not stop it |
| 5 | A service started earlier by the script still runs | It is the service of an earlier run that was not stopped: `bash tools/service-stop.sh`, then step 2 once more |

### 3. Check

Put the folder of the run and the port in the first two lines:

```bash
RUN=out/runs/<folder printed by step 2>
PORT=8080
{
  echo "GET /health"
  curl -s --max-time 5 "http://127.0.0.1:$PORT/health"; echo
  echo "GET /ui/"
  curl -s --max-time 5 -o /dev/null -w "%{http_code}\n" "http://127.0.0.1:$PORT/ui/"
} > "$RUN/responses.txt"
cat "$RUN/responses.txt"
head -n 5 "$RUN/service.log"
```

The service is well when the body of `/health` holds `"status":"ok"` and
`/ui/` answers `200`. The first lines of the log name the version and the
folder of the program, and the address it listens on.

### 4. Stop

```bash
bash tools/service-stop.sh; echo "exit code $?"
netstat -ano | grep ":8080 "
```

Use the port of the run in the second line. The script prints how the
service stopped (`Ctrl+Break`, or ended by force when it did not answer to
it) and whether the port is free; it writes the same to `stop.txt` of the
folder of the run. Exit code 0: stopped, port free. After the stop
`netstat` shows no line with the state `LISTENING` for the port. Lines in
the state `TIME_WAIT` with the process id 0 are closed connections of the
checks: they belong to no process and go away by themselves within a few
minutes.

### 5. Write the summary

Write `summary.md` in the folder of the run with the Write tool. When step
2 stopped the run, leave out what did not happen:

```markdown
# Run <date and time of the folder>

Result: works | does not work (<why, in one line>) | not started (<why>)
Program: out/build/windows-vs2019-release/src/Release/ev-charging-service.exe
Build: not needed | built, out/runs/<date>_build/ | not built
Port: 8080
Process: <process id>

GET /health: <body>
GET /ui/: <status code>
Stopped: <how>, port free | <what is left>

First lines of the log:

    <the first lines of service.log>

Files: command.txt, settings.txt, service.log, responses.txt, stop.txt.
```

### 6. Answer the owner

A few lines, nothing else:

- works: `The service works: /health {"status":"ok","version":"0.1.0"},
  /ui/ 200; stopped, port 8080 free.` and the folder of the run;
- does not work: what failed, the line of the log that says why, that the
  service is stopped, and the folder;
- port taken: `Port 8080 is held by process <id> (<program>); nothing was
  started and that process was not touched.` and the folder.

## Linux

On the Linux host the service runs from `out/build/linux-release/src/`;
the scripts of this skill stop with exit code 6 there, and the skill has
no steps for Linux yet.
