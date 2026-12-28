#!/usr/bin/env bash
set -euo pipefail

# Stops the service that tools/service-start.sh started, and only that
# process. Windows only, in Git Bash.
#
# Usage, from anywhere inside the repository:
#
#   bash tools/service-stop.sh
#
# The process id comes from out/service.state, written by the start. Before
# anything is sent, tools/service-windows.ps1 checks that the process with
# that id still runs the program of the service from this repository: a
# process id that Windows has given to another program since is left alone.
# No process is looked up by its name, so a service started by hand or from
# another folder is never touched.
#
# The stop is the one a person makes: Ctrl+Break in the console of the
# service, which first stops every station, one after another, then closes
# the port, writes its last log line and exits with code 0. A station
# takes up to 10 seconds to end, and its stop writes a line to the log of
# the service, so the wait has no fixed length: the script waits as long
# as the log keeps growing, and ends the service by force only when it is
# still there 15 seconds after its last log line. Either way the console
# of the caller keeps its code page: the service runs in a console of its
# own.
#
# The result goes to stop.txt in the folder of the run, and to the output:
# how the service stopped, after how long, and whether the port is free.
#
# Exit codes:
#   0  the service stopped and its port is free, or nothing was running
#   1  the service could not be stopped, or another program now listens on
#      the port
#   6  this is not Windows

umask 077

root=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
cd "$root"

case "$(uname -s)" in
    MINGW* | MSYS* | CYGWIN*) ;;
    *)
        echo "service-stop.sh: only Windows (Git Bash) is supported for now" >&2
        exit 6
        ;;
esac

state=out/service.state
helper_win=$(cygpath -w tools/service-windows.ps1)
# How long the service may go without a new line in its log while it
# stops, in seconds: the 10 seconds a station may take to end, and 5 more.
quiet_wait=15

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

if [ ! -f "$state" ]; then
    echo "service-stop.sh: no service started by tools/service-start.sh is known; nothing to stop"
    exit 0
fi

pid=$(sed -n 's/^pid=//p' "$state")
port=$(sed -n 's/^port=//p' "$state")
run=$(sed -n 's/^run=//p' "$state")
program=$(sed -n 's/^program=//p' "$state")
program_win=$(cygpath -w "$program")

# alive: true while the process of the state still runs the service.
alive() {
    win_helper alive "$pid" "$program_win" > /dev/null 2>&1
}

# log_size: the size of the log of the service in bytes, 0 when there is
# none.
log_size() {
    if [ -n "$run" ] && [ -f "$run/service.log" ]; then
        wc -c < "$run/service.log" | tr -d ' '
    else
        echo 0
    fi
}

how=
started=$SECONDS
if ! alive; then
    how="it had already ended"
else
    if win_helper stop "$pid" "$program_win" > /dev/null 2>&1; then
        last_size=$(log_size)
        last_line=$SECONDS
        while alive && [ $((SECONDS - last_line)) -lt "$quiet_wait" ]; do
            sleep 0.25
            size=$(log_size)
            if [ "$size" != "$last_size" ]; then
                last_size=$size
                last_line=$SECONDS
            fi
        done
    fi
    if ! alive; then
        how="Ctrl+Break"
    else
        win_helper kill "$pid" "$program_win" > /dev/null 2>&1 || true
        sleep 0.5
        if alive; then
            echo "service-stop.sh: process $pid of the service does not stop; it is left as it is" >&2
            exit 1
        fi
        how="ended by force, $quiet_wait seconds after its last log line, without an answer to Ctrl+Break"
    fi
fi
seconds=$((SECONDS - started))

# The port closes with the process; a moment may pass before the system
# shows it.
holders=$(listeners "$port")
for _ in 1 2 3 4; do
    [ -z "$holders" ] && break
    sleep 0.5
    holders=$(listeners "$port")
done
if [ -z "$holders" ]; then
    port_line="port $port is free"
else
    port_line="port $port is held by process $holders"
fi

rm -f "$state"
if [ -n "$run" ] && [ -d "$run" ]; then
    {
        echo "pid=$pid"
        echo "stopped: $how"
        echo "seconds: $seconds"
        echo "$port_line"
    } > "$run/stop.txt"
fi

if [ "$how" = "it had already ended" ]; then
    echo "service-stop.sh: process $pid had already ended; $port_line"
else
    echo "service-stop.sh: process $pid stopped ($how, after $seconds s); $port_line"
fi
if [ -n "$holders" ]; then
    exit 1
fi
