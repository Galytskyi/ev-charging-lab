#!/usr/bin/env bash
set -euo pipefail

# Starts the service built by the preset windows-vs2019-release in the
# background and waits until it answers on /health. Windows only, in Git
# Bash; tools/service-stop.sh stops it again.
#
# Usage, from anywhere inside the repository:
#
#   bash tools/service-start.sh
#
# The service takes its settings from the environment, as always: the port
# is EVC_PORT, 8080 when it is not set. When EVC_STATION_EXECUTABLE is not
# set, the script sets it to the station program of the same build, so
# the service can start stations as processes. Before the start the
# script:
#   - reads the settings with --check-config, so a wrong setting stops here;
#   - refuses to start a second service while the one it started earlier
#     still runs;
#   - looks whether another program listens on the port; if one does, it
#     names that program and its process id and stops, without touching it.
#
# The service runs in a hidden console of its own (tools/service-windows.ps1
# says why). Its process id, port and folder of the run are kept in
# out/service.state, which tools/service-stop.sh reads: the stop ends only
# that process.
#
# Everything of one run goes to a new folder out/runs/<date>_run/:
#   command.txt         the program, its folder and the time of the start
#   settings.txt        what --check-config printed; a value whose name says
#                       it is a secret is replaced by <hidden>
#   service.log         the log of the service (its standard output)
#   service-errors.log  its error output
#   start.txt           the process id, the port, how long /health took
# The last line printed is the folder of the run.
#
# Exit codes:
#   0  the service runs and answered {"status":"ok"} on /health
#   1  the service did not answer within 10 seconds, or ended; it is
#      stopped, and the end of its log is printed
#   2  a settings error: --check-config refused the settings
#   3  the program is not built yet
#   4  another program listens on the port; nothing was started
#   5  the service this script started earlier still runs
#   6  this is not Windows

umask 077

root=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
cd "$root"

case "$(uname -s)" in
    MINGW* | MSYS* | CYGWIN*) ;;
    *)
        echo "service-start.sh: only Windows (Git Bash) is supported for now" >&2
        exit 6
        ;;
esac

program=out/build/windows-vs2019-release/src/Release/ev-charging-service.exe
station_program=out/build/windows-vs2019-release/station/Release/ev-charging-station.exe
state=out/service.state
helper=tools/service-windows.ps1
# How long the service may take to answer on /health, in seconds.
health_wait=10

if [ ! -f "$program" ]; then
    echo "service-start.sh: $program is not built yet; build the project first" >&2
    exit 3
fi

# The station program of the same build, unless the caller names another.
if [ -z "${EVC_STATION_EXECUTABLE+set}" ] && [ -f "$station_program" ]; then
    EVC_STATION_EXECUTABLE=$(cygpath -w "$root/$station_program")
    export EVC_STATION_EXECUTABLE
fi

program_win=$(cygpath -w "$program")
helper_win=$(cygpath -w "$helper")

# win_helper <action> <arguments...>: runs the PowerShell helper, which
# reads nothing from the standard input.
win_helper() {
    powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass \
        -File "$helper_win" "$@" < /dev/null
}

# listeners <port>: prints the process id of each program that listens on
# the TCP port, IPv4 or IPv6. A listening socket is known by its foreign
# address 0.0.0.0:0 or [::]:0; the word LISTENING is not used, since
# Windows translates it.
listeners() {
    netstat -ano | tr -d '\r' | awk -v port="$1" '
        $1 == "TCP" && $2 ~ (":" port "$") && $3 ~ /^(0\.0\.0\.0|\[::\]):0$/ { print $NF }
    ' | sort -u
}

# A service started earlier by this script and not stopped yet.
if [ -f "$state" ]; then
    old_pid=$(sed -n 's/^pid=//p' "$state")
    old_run=$(sed -n 's/^run=//p' "$state")
    if [ -n "$old_pid" ] && win_helper alive "$old_pid" "$program_win" > /dev/null 2>&1; then
        echo "service-start.sh: the service started earlier still runs (process $old_pid, run $old_run); stop it with tools/service-stop.sh" >&2
        exit 5
    fi
    # Its process has ended: the state is left over and goes.
    rm -f "$state"
fi

run="out/runs/$(date +%Y-%m-%d_%H%M%S)_run"
mkdir -p "$run"

# The settings, read the same way the service reads them.
settings_code=0
"$program" --check-config > "$run/settings.raw" 2>&1 || settings_code=$?
sed -E 's/^([A-Za-z0-9_]*(TOKEN|PASSWORD|SECRET|KEY)[A-Za-z0-9_]*)=.*/\1=<hidden>/' \
    "$run/settings.raw" > "$run/settings.txt"
rm -f "$run/settings.raw"
if [ "$settings_code" -ne 0 ]; then
    cat "$run/settings.txt" >&2
    echo "service-start.sh: the settings were refused (exit code $settings_code); nothing was started" >&2
    echo "$run"
    exit 2
fi

# --check-config accepted the port: digits only, from 1 to 65535, leading
# zeros allowed, so it is read as a decimal number.
port=$((10#${EVC_PORT:-8080}))

holders=$(listeners "$port")
if [ -n "$holders" ]; then
    for holder in $holders; do
        name=$(win_helper name "$holder" 2> /dev/null) || name="a process that has just ended"
        echo "service-start.sh: port $port is held by process $holder ($name); it is not touched" >&2
    done
    echo "service-start.sh: nothing was started; free the port or set EVC_PORT to another port" >&2
    echo "$run"
    exit 4
fi

{
    echo "program: $program"
    echo "folder: $root"
    echo "started: $(date -u +%Y-%m-%dT%H:%M:%SZ)"
    echo "command: EVC_PORT=${EVC_PORT-} (unset means 8080) EVC_STATION_EXECUTABLE=${EVC_STATION_EXECUTABLE-} $program"
} > "$run/command.txt"

# The service inherits the standard handles of the helper, so they are
# /dev/null here, never a pipe: a pipe would stay open while the service
# runs and keep the caller of this script waiting. The helper writes the
# process id, or why the start failed, to a temporary file instead.
result=$(mktemp "${TMPDIR:-/tmp}/service-start.XXXXXX")
trap 'rm -f "$result"' EXIT
start_code=0
win_helper start "$program_win" "$(cygpath -w "$root")" \
    "$(cygpath -w "$run/service.log")" "$(cygpath -w "$run/service-errors.log")" \
    "$(cygpath -w "$result")" > /dev/null 2>&1 || start_code=$?
if [ "$start_code" -ne 0 ]; then
    cat "$result" >&2
    echo "service-start.sh: the service could not be started (exit code $start_code)" >&2
    echo "$run"
    exit 1
fi
pid=$(tr -d '\r\n' < "$result")

printf 'pid=%s\nport=%s\nrun=%s\nprogram=%s\n' "$pid" "$port" "$run" "$program" > "$state"

# Wait for {"status":"ok"} on /health; stop early when the service ends or
# writes an error.
answered=no
started=$SECONDS
while [ $((SECONDS - started)) -lt "$health_wait" ]; do
    body=$(curl -s --max-time 1 "http://127.0.0.1:$port/health" || true)
    case "$body" in
        *'"status":"ok"'*)
            answered=yes
            break
            ;;
    esac
    if grep -q ' ERROR ' "$run/service.log" 2> /dev/null; then
        break
    fi
    if ! win_helper alive "$pid" "$program_win" > /dev/null 2>&1; then
        break
    fi
    sleep 0.25
done
seconds=$((SECONDS - started))

if [ "$answered" != yes ]; then
    echo "service-start.sh: the service did not answer on /health within $health_wait seconds; the end of its log:" >&2
    tail -n 5 "$run/service.log" >&2 || true
    bash tools/service-stop.sh >&2 || true
    echo "$run"
    exit 1
fi

printf 'pid=%s\nport=%s\nhealth after: %s s\n' "$pid" "$port" "$seconds" > "$run/start.txt"
echo "service-start.sh: the service runs as process $pid on port $port; /health answered after $seconds s"
echo "$run"
