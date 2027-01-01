# text

UTF-8 text at the boundaries of the system, shared by the service and the
station program `ev-charging-station`. Inside both programs text is UTF-8 in
`std::string`; this module is where it crosses the boundary of Windows and
reaches the console:

- `text_windows.h` converts between UTF-8 and UTF-16, the form of the
  Windows API, and reads the command line of `wmain`;
- `environment.h` reads environment variables as UTF-8;
- `console.h` keeps the Windows console in UTF-8 while a program runs;
- `log.h` writes the log, one UTF-8 line for each event.

Uses the standard library and the Windows API only, and no module of the
service, so the station program links it without the service.
