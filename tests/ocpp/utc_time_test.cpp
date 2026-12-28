// Tests of the times of OCPP messages: a time is written in UTC with whole
// seconds, and read back from the forms of ISO 8601 in UTC or in a zone
// with its offset from UTC; a date that does not exist and a time without
// a zone are not read.
//

#include "ocpp/utc_time.h"

#include <chrono>
#include <gtest/gtest.h>
#include <string>

namespace
{
    using namespace ev_charging::ocpp;

    // The time of a count of seconds from 1970-01-01T00:00:00Z.
    //
    UtcTime at_seconds( const long long seconds )
    {
        return UtcTime( std::chrono::seconds( seconds ) );
    }

    // 2026-12-20T10:20:30Z, the time of the examples of the API.
    //
    constexpr long long example_seconds = 1797762030;

    TEST( OcppUtcTime, WritesTheDateAndTimeInUtcWithWholeSeconds )
    {
        EXPECT_EQ( write_utc_time( at_seconds( 0 ) ), "1970-01-01T00:00:00Z" );
        EXPECT_EQ( write_utc_time( at_seconds( example_seconds ) ), "2026-12-20T10:20:30Z" );
        EXPECT_EQ( write_utc_time( at_seconds( -1 ) ), "1969-12-31T23:59:59Z" );
    }

    TEST( OcppUtcTime, RoundsAFractionOfASecondDown )
    {
        const UtcTime time = at_seconds( example_seconds ) + std::chrono::milliseconds( 999 );

        EXPECT_EQ( write_utc_time( time ), "2026-12-20T10:20:30Z" );
    }

    TEST( OcppUtcTime, ReadsTheTimeItWrites )
    {
        EXPECT_EQ( read_utc_time( "2026-12-20T10:20:30Z" ), at_seconds( example_seconds ) );
        EXPECT_EQ( read_utc_time( "1969-12-31T23:59:59Z" ), at_seconds( -1 ) );
    }

    TEST( OcppUtcTime, ReadsAFractionAndTheZonePlusZero )
    {
        EXPECT_EQ( read_utc_time( "2026-12-20T10:20:30.125Z" ), at_seconds( example_seconds ) );
        EXPECT_EQ( read_utc_time( "2026-12-20T10:20:30+00:00" ), at_seconds( example_seconds ) );
        EXPECT_EQ( read_utc_time( "2026-12-20T10:20:30.5+00:00" ), at_seconds( example_seconds ) );
    }

    TEST( OcppUtcTime, ReadsTheLeapDayOfALeapYearOnly )
    {
        EXPECT_EQ( read_utc_time( "2024-02-29T00:00:00Z" ), at_seconds( 1709164800 ) );
        EXPECT_FALSE( read_utc_time( "2023-02-29T00:00:00Z" ) );
        EXPECT_FALSE( read_utc_time( "2100-02-29T00:00:00Z" ) );
    }

    TEST( OcppUtcTime, RefusesADateOrATimeThatDoesNotExist )
    {
        EXPECT_FALSE( read_utc_time( "2026-02-30T10:20:30Z" ) );
        EXPECT_FALSE( read_utc_time( "2026-13-01T10:20:30Z" ) );
        EXPECT_FALSE( read_utc_time( "2026-00-01T10:20:30Z" ) );
        EXPECT_FALSE( read_utc_time( "2026-12-00T10:20:30Z" ) );
        EXPECT_FALSE( read_utc_time( "2026-12-20T24:00:00Z" ) );
        EXPECT_FALSE( read_utc_time( "2026-12-20T10:60:00Z" ) );
        EXPECT_FALSE( read_utc_time( "2026-12-20T10:20:60Z" ) );
    }

    // An offset after UTC is taken off and one before it added, also
    // across the end of a day, of a month and of a year.
    //
    TEST( OcppUtcTime, ReadsATimeInAnotherZoneAsUtc )
    {
        EXPECT_EQ( read_utc_time( "2026-12-20T12:20:30+02:00" ), at_seconds( example_seconds ) );
        EXPECT_EQ( read_utc_time( "2026-12-20T05:20:30-05:00" ), at_seconds( example_seconds ) );
        EXPECT_EQ( read_utc_time( "2026-12-20T15:50:30.75+05:30" ), at_seconds( example_seconds ) );
        EXPECT_EQ( read_utc_time( "2026-12-20T10:20:30-00:00" ), at_seconds( example_seconds ) );
        EXPECT_EQ( read_utc_time( "1970-01-01T02:00:00+02:00" ), at_seconds( 0 ) );
        EXPECT_EQ( read_utc_time( "1969-12-31T23:00:00-01:00" ), at_seconds( 0 ) );
        EXPECT_EQ( read_utc_time( "1970-01-01T23:59:00+23:59" ), at_seconds( 0 ) );
    }

    TEST( OcppUtcTime, RefusesATimeWithoutAZoneOrWithABrokenOne )
    {
        EXPECT_FALSE( read_utc_time( "2026-12-20T10:20:30" ) );
        EXPECT_FALSE( read_utc_time( "2026-12-20T10:20:30z" ) );
        EXPECT_FALSE( read_utc_time( "2026-12-20T10:20:30.Z" ) );
        EXPECT_FALSE( read_utc_time( "2026-12-20T12:20:30+24:00" ) );
        EXPECT_FALSE( read_utc_time( "2026-12-20T12:20:30+02:60" ) );
        EXPECT_FALSE( read_utc_time( "2026-12-20T12:20:30+0200" ) );
        EXPECT_FALSE( read_utc_time( "2026-12-20T12:20:30+02" ) );
        EXPECT_FALSE( read_utc_time( "2026-12-20T12:20:30 02:00" ) );
        EXPECT_FALSE( read_utc_time( "2026-12-20T12:20:30+02:00Z" ) );
        EXPECT_FALSE( read_utc_time( "2026-12-20T12:20:30+0a:00" ) );
    }

    TEST( OcppUtcTime, RefusesOtherForms )
    {
        EXPECT_FALSE( read_utc_time( "" ) );
        EXPECT_FALSE( read_utc_time( "2026-12-20 10:20:30Z" ) );
        EXPECT_FALSE( read_utc_time( "2026-12-20" ) );
        EXPECT_FALSE( read_utc_time( "26-12-20T10:20:30Z" ) );
        EXPECT_FALSE( read_utc_time( "2026-12-2OT10:20:30Z" ) );
        EXPECT_FALSE( read_utc_time( "Київ-12-20T10:20:30Z" ) );
    }
}  // namespace
