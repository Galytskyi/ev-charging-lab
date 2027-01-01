# infrastructure

Implements the ports of application: the two station runtimes (process on
Windows, container on Linux), the clock and the random bytes of the
system, storage. It answers the OCPP messages of the stations with the
module ocpp; the WebSocket connections that bring them are in the module
http. It uses application, ocpp and text.

`paths.h` turns paths into UTF-8 text and back. The conversion of text
between UTF-8 and UTF-16, the environment variables, the console and the
log are in the module [text](../text/README.md), which the station program
shares.

`folder_files.h` reads a file of one folder by a relative path that comes
from outside, such as the path of a request, and never a file outside
that folder; it also reads every file of one kind of a folder, such as
the descriptions of the MCP tools.

`station_messages.h` answers the OCPP frames of the stations with the
protocol of their version, applies their events to the list of
stations, and writes every frame, in both directions, to the log.

`periodic_task.h` runs a task once every period on a thread of its
own, such as the check of the timeouts of the stations.

`system_clock.h` is the clock of the system behind the clock port of
application, and `system_random.h` the random bytes of the system behind
its random source port.

`process_station_runtime.h` is the station runtime of Windows: it starts
each station as a process of `ev-charging-station.exe` with the settings of
the station in its environment, keeps the processes in a job object that
ends them with the service, and writes the output of each station to
`logs/stations/<id>.log` next to the service.

`container_station_runtime.h` is the station runtime of Linux: it starts
each station as a container `evc-<id>` of the station image through the
container command, podman or docker, in the network `evc-stations`, with
the settings of the station only in the environment of the command.

`command.h` starts a program with a list of arguments, never through a
shell, with the environment it is given and its output in one file:
`CreateProcessW` on Windows, `posix_spawnp` on Linux. Both station runtimes
start their programs with it.

`station_profiles.h` reads the station profiles, the JSON files of one
folder, and refuses a broken file with a message that names the file and
the field.

`locales.h` reads the translation files of the page, one JSON file per
language named by its ISO 639-1 code, and gives the languages that are
available; a broken file is skipped with a line for the log that names
the file and the reason.
