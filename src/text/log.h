#pragma once

// The log of the service: one line of UTF-8 text on the standard output for
// each event, in the form
//
//   2026-12-20T10:20:30Z INFO ev-charging-service 0.1.0 runs from <folder>
//
// that is, the time in UTC, the level and the message. The message may hold
// any letter; a line break in it becomes a space, so one event is always
// one line.
//

#include <chrono>
#include <string>
#include <string_view>

namespace ev_charging::text
{
    // How much an event matters.
    //
    enum class LogLevel
    {
        info,  // The service works as it should and says what it does
        error  // Something failed and needs a person to look at it
    };

    // Builds the line of the log for one event, with the line break at its
    // end. The time is written in UTC to the second.
    //
    std::string format_log_line( std::chrono::system_clock::time_point time, LogLevel level, std::string_view message );

    // Writes one event to the standard output at the current time and
    // flushes it, so the line is seen at once. Lines written by several
    // threads at the same time do not mix.
    //
    void write_log( LogLevel level, std::string_view message );
}  // namespace ev_charging::text
