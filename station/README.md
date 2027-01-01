# station

The station simulator `ev-charging-station`: the program of one station. It
runs as a local process on Windows and inside a container on Linux. It
connects to the service, sends heartbeats and reports the state of its
connectors; charging sessions come later.

`src/` holds the program, built by `CMakeLists.txt` from the root of the
repository:

| File | What it does |
|---|---|
| `main.cpp` | Turns the command line into UTF-8 and hands it to `program.h` |
| `program.h` | `--version`, `--help`, the exit codes, the run of the station |
| `station_settings.h` | Reads `EVC_STATION_ID`, `EVC_SERVICE_URL`, `EVC_STATION_TOKEN` and `EVC_STATION_PROFILE`; a wrong one is code 2 |
| `profile_text.h` | Reads the profile from the JSON text of `EVC_STATION_PROFILE` |
| `station_client.h` | The WebSocket connection and the OCPP 1.6J messages: `BootNotification`, `StatusNotification`, `Heartbeat`, connecting again; a close with code 1000 ends the station |
| `stop_request.h` | Ctrl+C, Ctrl+Break, the closing of the console, SIGTERM: exit with code 0 |

The program uses only the modules `domain`, `ocpp` and `text` of `src/`,
never the service itself.

Build it and see its version, in PowerShell from the root of the
repository:

```powershell
cmake --build --preset windows-vs2019-release --target ev-charging-station
.\out\build\windows-vs2019-release\station\Release\ev-charging-station.exe --version
```

How to run it by hand, its settings and its output are in
[docs/station-simulator.md](../docs/station-simulator.md); the test
`ctest --preset windows-vs2019-release -R station` runs it against a
server of the service.

`profiles/` holds the station profiles: one JSON file per type of station
(AC or DC, connectors, power). The service reads them at startup and
passes one, whole, to each station it starts.
