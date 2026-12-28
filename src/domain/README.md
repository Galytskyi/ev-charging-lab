# domain

Station, charging session, their states and the rules of state changes
(the states of a station and their timeouts are in `station_state.h`);
the station profile and its rules (`station_profile.h`), the events of a
station that the OCPP library reads from its messages (`station_events.h`),
an event of the log of a station, what happened to it and when
(`station_log_event.h`),
the place of a station on the map and its rules (`station_location.h`),
the languages of the page, their ISO 639-1 codes and the rules of the
languages users may pick (`languages.h`),
and the UTF-8 checks those rules need (`utf8_text.h`).
Uses the standard library only: no HTTP, no processes, no containers, no database, no clock.
