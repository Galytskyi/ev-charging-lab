# The C++ Service

Six modules, the module `text` that the station program shares, and a
thin `main`. Each module folder has a README with the boundary it must
respect.

| Module | Holds | May use |
|---|---|---|
| [domain](domain/README.md) | Station, charging session, states and rules | The standard library only |
| [application](application/README.md) | Use cases and the ports they need | domain |
| [ocpp](ocpp/README.md) | OCPP frames and messages, read into the events of a station and written from them | domain |
| [http](http/README.md) | Request parsing, routing, reply building; the WebSocket connections of the stations and the check of the request that opens one | application |
| [infrastructure](infrastructure/README.md) | Station runtimes (process, container), the answers to the messages of the stations, the clock and the random bytes of the system, storage | application, ocpp, text |
| [composition](composition/README.md) | Settings, wiring, route groups | Every module |
| [text](text/README.md) | UTF-8 text at the boundaries: UTF-16 on Windows, environment variables, console, log; shared with the station program | The standard library and the Windows API only |

The direction is one way. `main.cpp` only builds the application through
`composition` and returns the exit code.
