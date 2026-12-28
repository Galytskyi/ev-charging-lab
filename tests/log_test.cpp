// Tests the form of a line of the log: the time in UTC, the level and the
// message, which keeps letters of any language and an emoji, and stays on
// one line.
//

#include "text/log.h"

#include <chrono>
#include <gtest/gtest.h>
#include <string>

namespace
{
    using ev_charging::text::format_log_line;
    using ev_charging::text::LogLevel;

    // 2026-12-20T10:20:30Z as a point in time: the seconds since the start
    // of 1970 in UTC, as the date command of Linux computes them
    // (date -u -d 2026-12-20T10:20:30Z +%s).
    //
    const std::chrono::system_clock::time_point sample_time =
        std::chrono::system_clock::time_point( std::chrono::seconds( 1797762030 ) );

    // A line holds the time, the level and the message, and a line break.
    //
    TEST( LogLine, HoldsTheTimeTheLevelAndTheMessage )
    {
        EXPECT_EQ( format_log_line( sample_time, LogLevel::info, "started" ), "2026-12-20T10:20:30Z INFO started\n" );
        EXPECT_EQ( format_log_line( sample_time, LogLevel::error, "failed" ), "2026-12-20T10:20:30Z ERROR failed\n" );
    }

    // A message in several languages with an emoji is written unchanged.
    //
    TEST( LogLine, KeepsTheLettersOfTheMessage )
    {
        EXPECT_EQ(
            format_log_line( sample_time, LogLevel::info, "Київ Подъезд Crème 🔌" ),
            "2026-12-20T10:20:30Z INFO Київ Подъезд Crème 🔌\n" );
    }

    // A line break in the message becomes a space, so the event stays one
    // line.
    //
    TEST( LogLine, KeepsAnEventOnOneLine )
    {
        EXPECT_EQ(
            format_log_line( sample_time, LogLevel::info, "Київ\r\nCrème" ),
            "2026-12-20T10:20:30Z INFO Київ  Crème\n" );
    }
}  // namespace
