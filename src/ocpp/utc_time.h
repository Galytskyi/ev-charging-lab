#pragma once

// The times of OCPP messages, such as currentTime of the answer to a
// heartbeat: text in ISO 8601 with the date, the time and the zone.
//
//   written   2026-12-20T10:20:30Z         whole seconds in UTC, as the
//                                          API writes
//   read      2026-12-20T10:20:30Z
//             2026-12-20T10:20:30.123Z     the fraction is dropped
//             2026-12-20T10:20:30+00:00
//             2026-12-20T12:20:30+02:00    10:20:30 in UTC
//             2026-12-20T05:20:30-05:00    10:20:30 in UTC
//
// A time is read in any zone that names its offset from UTC and is kept
// in UTC, as the service and its stations keep every time; a time without
// a zone is not read, since its moment is not known. The date is counted
// in the proleptic Gregorian calendar, without the time functions of the
// system, so the result is the same on every system.
//

#include <chrono>
#include <optional>
#include <string>
#include <string_view>

namespace ev_charging::ocpp
{
    // A moment in time. The clock of the system counts from
    // 1970-01-01T00:00:00Z.
    //
    using UtcTime = std::chrono::system_clock::time_point;

    // Writes a time as "YYYY-MM-DDTHH:MM:SSZ", rounded down to the second.
    // The year must have four digits, 0000 to 9999.
    //
    std::string write_utc_time( UtcTime time );

    // Reads "YYYY-MM-DDTHH:MM:SS", an optional fraction of a second after a
    // dot, and the zone: "Z", or the offset from UTC "+HH:MM" or "-HH:MM"
    // of at most 23:59, and gives the moment in UTC. Gives nothing when
    // the text is not of this form or names a date or a time that does
    // not exist, such as February 30 or the hour 24.
    //
    std::optional<UtcTime> read_utc_time( std::string_view text );
}  // namespace ev_charging::ocpp
