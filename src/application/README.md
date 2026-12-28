# application

Use cases: start a station, stop it, list stations, follow charging sessions.
The list of the stations in memory and the events that change them
(`station_list.h`), with the event log of each station: its last 200
events (`station_event_log.h`).
The use case that starts a station: it checks the name, the place on the map and the profile,
gives the station an id and a token and asks the runtime to start it
(`start_station.h`).
The use case that stops a station: it makes the station `stopping` at once
and, on a thread of its own, asks the runtime to end the program and takes
the station out of the list (`stop_station.h`).
The languages of the page: the languages that are available and the
setting of the administrator, which languages users may pick and the
default one, kept in memory (`language_settings.h`).
Declares the ports (interfaces) that infrastructure implements: the clock
(`clock.h`), so the timeouts of the stations are tested with a clock of
the test; the station runtime (`station_runtime.h`), which starts and
stops the program of a station; and the source of random bytes
(`random_source.h`) for the ids and the tokens of the stations. Uses
domain.
