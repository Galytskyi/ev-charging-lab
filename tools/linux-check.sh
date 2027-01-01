#!/usr/bin/env bash
set -euo pipefail

# Builds and tests the working tree on a Linux test host, the way the Linux
# job of GitHub Actions does: inside an ubuntu:24.04 container, with GCC 13,
# CMake and Ninja from Ubuntu and the preset linux-release. It finds what
# GCC refuses and Visual Studio lets through, before a push. Runs on
# Windows in Git Bash (or on any Linux) and reaches the host over SSH.
#
# Usage, from anywhere inside the repository:
#
#   EVC_TEST_HOST=<ssh destination> bash tools/linux-check.sh probe
#   EVC_TEST_HOST=<ssh destination> bash tools/linux-check.sh run
#   EVC_TEST_HOST=<ssh destination> bash tools/linux-check.sh clean
#
# EVC_TEST_HOST is what ssh takes: a host, user@host or a name of
# ~/.ssh/config. SSH must log in with a key, without a password.
#
#   probe  only reads: the system, GCC, CMake, Podman, the processors, the
#          load, the free space, and whether the folder of the check is
#          there. Changes nothing on the host.
#   run    copies the files of the working tree that git knows (tracked,
#          and new files that are not ignored) to the host, then builds
#          with "-k 0", so one run shows every error of the compiler, not
#          only the first, and runs ctest when the build passed. The first
#          run pulls the image and installs the tools once, as the image
#          evc-gcc-check:local; later runs reuse it and the build folder,
#          so only the changed files are built again (the copy keeps the
#          times of the files).
#   clean  removes all the check left on the host: the folder, the image,
#          the helper process of Podman; then checks that nothing is left
#          (LEFT: lines) and lists the files of the home folder changed
#          since the first run (CHANGED: lines). A CHANGED file may be the
#          work of a person logged in at the same time, so it is listed
#          for a look, not removed.
#
# Everything the check puts on the host is in ~/ev-charging/gcc-check:
# the sources, the build, and all Podman writes - its images, database,
# cache, runtime and temporary files - because the script points Podman's
# folders (--root, --runroot, --tmpdir, TMPDIR and XDG_*) there. Without
# the XDG_* folders, Podman would put a cache into ~/.local/share and lose
# its state between two SSH sessions. ~/ev-charging itself is removed by
# clean only when run made it; a ~/ev-charging that was there before, such
# as a deployed service, is never touched.
#
# The host needs Podman (or its docker emulation); no root, no sudo and no
# installed package. Podman runs rootless; a user without /etc/subuid
# ranges works too (ignore_chown_errors). The build runs with "nice -n 19"
# and two jobs, so other services of the host keep their processors.
#
# Each command writes to a new folder out/runs/<date>_linux-<command>/:
#   <command>.log  all the host printed
#   errors.txt     run: the errors and warnings of the compiler, each once
# The state of the check (when it started, whether run made ~/ev-charging)
# is kept in out/linux-check.state, which clean reads and removes. The
# last line printed is the folder of the run.
#
# Exit codes:
#   0  probe or clean: done; run: built without errors and warnings, and
#      all tests passed
#   1  run: the build failed or a test failed; clean: a LEFT: line
#   2  EVC_TEST_HOST is not set, or the command is unknown
#   3  the host: SSH failed, or the image could not be prepared

umask 077

root=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
cd "$root"

command=${1:-}
host=${EVC_TEST_HOST:-}
if [ -z "$host" ]; then
    echo "linux-check.sh: set EVC_TEST_HOST to the ssh destination of the test host" >&2
    exit 2
fi
case "$command" in
    probe | run | clean) ;;
    *)
        echo "usage: EVC_TEST_HOST=<ssh destination> bash tools/linux-check.sh probe|run|clean" >&2
        exit 2
        ;;
esac

state=out/linux-check.state
run_folder="out/runs/$(date +%Y-%m-%d_%H%M%S)_linux-$command"
mkdir -p "$run_folder"
log="$run_folder/$command.log"

# host_script <script>: runs a bash script on the host; its output goes to
# the log and to the screen. LogLevel=ERROR hides the login banner.
host_script() {
    ssh -o BatchMode=yes -o ConnectTimeout=15 -o ServerAliveInterval=30 -o LogLevel=ERROR \
        "$host" 'bash -s' <<<"$1" 2>&1 | tee -a "$log"
}

# The first lines of every script on the host: the folder of the check and
# the Podman command that keeps all its files in that folder.
prelude='
set -uo pipefail
umask 077
W="$HOME/ev-charging/gcc-check"
export TMPDIR="$W/tmp" XDG_RUNTIME_DIR="$W/xdg-runtime" XDG_DATA_HOME="$W/xdg-data" XDG_CONFIG_HOME="$W/xdg-config"
P="podman --root $W/storage --runroot $W/run --tmpdir $W/tmp --storage-driver vfs --storage-opt vfs.ignore_chown_errors=true --cgroup-manager cgroupfs --events-backend file"
IMAGE=localhost/evc-gcc-check:local
'

probe_script='
. /etc/os-release 2>/dev/null && echo "system: $PRETTY_NAME"
echo "user: $(whoami)"
for c in gcc cmake ninja podman; do printf "%s: " "$c"; "$c" --version 2>/dev/null | head -n 1 || echo "none"; done
echo "processors: $(nproc)"
echo "load: $(cut -d " " -f 1-3 /proc/loadavg)"
echo "free space in home: $(df -h "$HOME" | awk "NR == 2 { print \$4 }")"
grep -q "^$(whoami):" /etc/subuid 2>/dev/null && echo "subuid: yes" || echo "subuid: no (works, with ignore_chown_errors)"
[ -e "$W" ] && echo "folder of the check: there ($(du -sh "$W" | cut -f 1))" || echo "folder of the check: none"
'

build_script='
mkdir -p "$W/storage" "$W/run" "$W/tmp" "$W/xdg-runtime" "$W/xdg-data" "$W/xdg-config"
echo "== start $(date -u)"
if ! $P image exists "$IMAGE" 2>/dev/null; then
    echo "== prepare the image (once)"
    $P pull -q docker.io/library/ubuntu:24.04 >/dev/null || { echo "PREPARE_FAILED: pull"; exit 3; }
    $P rm -f evc-gcc-check-setup >/dev/null 2>&1
    $P run --name evc-gcc-check-setup docker.io/library/ubuntu:24.04 bash -c "
        export DEBIAN_FRONTEND=noninteractive
        A=\"-o APT::Sandbox::User=root -o Dpkg::Use-Pty=0\"
        apt-get \$A update -qq && apt-get \$A install -y -qq --no-install-recommends g++ cmake ninja-build >/tmp/apt.log 2>&1 \
            || { tail -n 30 /tmp/apt.log; exit 1; }" || { echo "PREPARE_FAILED: apt-get"; exit 3; }
    $P commit -q evc-gcc-check-setup "$IMAGE" >/dev/null || { echo "PREPARE_FAILED: commit"; exit 3; }
    $P rm -f evc-gcc-check-setup >/dev/null
    $P rmi -f docker.io/library/ubuntu:24.04 >/dev/null 2>&1
fi
nice -n 19 $P run --rm -v "$W/src:/src:Z" "$IMAGE" bash -c "
    g++ --version | head -n 1; cmake --version | head -n 1; echo \"ninja \$(ninja --version)\"
    cd /src
    cmake --preset linux-release >/tmp/configure.log 2>&1; r=\$?; [ \$r -ne 0 ] && cat /tmp/configure.log; echo \"CONFIGURE_EXIT=\$r\"
    [ \$r -ne 0 ] && exit 0
    nice -n 19 cmake --build --preset linux-release -- -k 0 -j2; r=\$?; echo \"BUILD_EXIT=\$r\"
    [ \$r -ne 0 ] && exit 0
    nice -n 19 ctest --preset linux-release; echo \"TEST_EXIT=\$?\"
" 2>&1 | grep -v -e "no subuid ranges" -e "rootless single mapping"
echo "== end $(date -u)"
'

clean_script='
if [ -d "$W" ]; then
    $P rm -a -f >/dev/null 2>&1
    $P rmi -a -f >/dev/null 2>&1
    pause="$XDG_RUNTIME_DIR/libpod/tmp/pause.pid"
    [ -f "$pause" ] && kill "$(cat "$pause")" 2>/dev/null && sleep 1
    chmod -R u+rwX "$W" && rm -rf "$W"
fi
[ "$REMOVE_ROOT" = yes ] && rmdir "$HOME/ev-charging" 2>/dev/null
echo "== left"
[ -e "$W" ] && echo "LEFT: $W"
[ "$REMOVE_ROOT" = yes ] && [ -e "$HOME/ev-charging" ] && echo "LEFT: $HOME/ev-charging"
pgrep -u "$(whoami)" -a -f "podman|conmon|catatonit|slirp4netns" | sed "s/^/LEFT: process /"
[ -n "$SINCE" ] && find "$HOME" -xdev -newermt "$SINCE" ! -path "$HOME" -printf "CHANGED: %p\n" 2>/dev/null
echo "== end"
'

case "$command" in
    probe)
        host_script "$prelude$probe_script" || exit 3
        ;;

    run)
        # Remember when the check began and whether ~/ev-charging was
        # there, once, for clean.
        if [ ! -f "$state" ]; then
            root_there=$(ssh -o BatchMode=yes -o ConnectTimeout=15 -o LogLevel=ERROR "$host" \
                'test -e "$HOME/ev-charging" && echo yes || echo no') || exit 3
            {
                echo "since=$(date -u '+%Y-%m-%d %H:%M:%S UTC')"
                echo "remove_root=$([ "$root_there" = no ] && echo yes || echo no)"
            } >"$state"
        fi

        # The files git knows, with their times, so Ninja builds again
        # only what changed. A file deleted here stays on the host until
        # clean; it is not built unless a CMakeLists.txt names it.
        echo "== copy the working tree" | tee -a "$log"
        git ls-files -z --cached --others --exclude-standard |
            tar --null -T - --ignore-failed-read -cf - 2>>"$log" |
            ssh -o BatchMode=yes -o ConnectTimeout=15 -o LogLevel=ERROR "$host" \
                'umask 077; mkdir -p "$HOME/ev-charging/gcc-check/src" && tar -x -C "$HOME/ev-charging/gcc-check/src"' ||
            exit 3

        host_script "$prelude$build_script" || true
        grep -q "PREPARE_FAILED" "$log" && exit 3

        # The errors and warnings of the compiler, each once, with the
        # path relative to the repository.
        grep -E "^/src/.*: (error|warning):" "$log" | sed 's#^/src/##' | sort -u >"$run_folder/errors.txt" || true
        echo "== errors and warnings: $(wc -l <"$run_folder/errors.txt")"
        grep -E "tests passed|^\s+[0-9]+ - .*\(Failed|Not Run|Timeout\)" "$log" || true
        echo "$run_folder"
        grep -q "BUILD_EXIT=0" "$log" && grep -q "TEST_EXIT=0" "$log" && [ ! -s "$run_folder/errors.txt" ] && exit 0
        exit 1
        ;;

    clean)
        since=""
        remove_root=no
        if [ -f "$state" ]; then
            since=$(sed -n 's/^since=//p' "$state")
            remove_root=$(sed -n 's/^remove_root=//p' "$state")
        fi
        host_script "SINCE='$since'; REMOVE_ROOT='$remove_root'$prelude$clean_script" || exit 3
        echo "$run_folder"
        if grep -q "^LEFT:" "$log"; then
            exit 1
        fi
        rm -f "$state"
        ;;
esac
