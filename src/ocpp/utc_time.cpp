#include "ocpp/utc_time.h"

#include <cstdint>

namespace ev_charging::ocpp
{
    namespace
    {
        constexpr std::int64_t seconds_per_minute = 60;
        constexpr std::int64_t seconds_per_hour = 60 * seconds_per_minute;
        constexpr std::int64_t seconds_per_day = 24 * seconds_per_hour;

        // The count of days from 1970-01-01, and the date back from it.
        // A year is split into the eras of 400 years, after which the
        // calendar repeats, and a year is counted from March, so the
        // leap day is its last day. This is the well-known algorithm of
        // the "days from civil" date conversion.
        //
        constexpr std::int64_t days_in_era = 146097;
        constexpr std::int64_t days_from_year_0_to_1970 = 719468;

        struct Date
        {
            std::int64_t year = 0;
            std::int64_t month = 0;  // 1 to 12
            std::int64_t day = 0;    // 1 to 31
        };

        std::int64_t days_from_date( const Date& date )
        {
            const std::int64_t year = date.month <= 2 ? date.year - 1 : date.year;
            const std::int64_t era = ( year >= 0 ? year : year - 399 ) / 400;
            const std::int64_t year_of_era = year - era * 400;
            const std::int64_t month_from_march = date.month > 2 ? date.month - 3 : date.month + 9;
            const std::int64_t day_of_year = ( 153 * month_from_march + 2 ) / 5 + date.day - 1;
            const std::int64_t day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;

            return era * days_in_era + day_of_era - days_from_year_0_to_1970;
        }

        Date date_from_days( const std::int64_t days_from_1970 )
        {
            const std::int64_t days = days_from_1970 + days_from_year_0_to_1970;
            const std::int64_t era = ( days >= 0 ? days : days - days_in_era + 1 ) / days_in_era;
            const std::int64_t day_of_era = days - era * days_in_era;
            const std::int64_t year_of_era =
                ( day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / ( days_in_era - 1 ) ) / 365;
            const std::int64_t day_of_year = day_of_era - ( 365 * year_of_era + year_of_era / 4 - year_of_era / 100 );
            const std::int64_t month_from_march = ( 5 * day_of_year + 2 ) / 153;
            const std::int64_t month = month_from_march < 10 ? month_from_march + 3 : month_from_march - 9;

            return Date{
                year_of_era + era * 400 + ( month <= 2 ? 1 : 0 ),
                month,
                day_of_year - ( 153 * month_from_march + 2 ) / 5 + 1,
            };
        }

        // Adds a number with a count of digits, zeros in front.
        //
        void append_digits( std::string& text, std::int64_t value, const int count )
        {
            std::string digits( static_cast<std::size_t>( count ), '0' );
            for ( int place = count - 1; place >= 0 && value > 0; --place )
            {
                digits[static_cast<std::size_t>( place )] = static_cast<char>( '0' + value % 10 );
                value /= 10;
            }
            text += digits;
        }

        // Reads a number of exactly count digits at a place of the text.
        //
        std::optional<std::int64_t>
        read_digits( const std::string_view text, const std::size_t place, const std::size_t count )
        {
            if ( text.size() < place + count )
            {
                return std::nullopt;
            }
            std::int64_t value = 0;
            for ( const char digit : text.substr( place, count ) )
            {
                if ( digit < '0' || digit > '9' )
                {
                    return std::nullopt;
                }
                value = value * 10 + ( digit - '0' );
            }

            return value;
        }

        // The length of "YYYY-MM-DDTHH:MM:SS", the zone UTC, and the
        // length of an offset from UTC, "+HH:MM" or "-HH:MM".
        //
        constexpr std::size_t date_and_time_size = 19;
        constexpr std::string_view zone_z = "Z";
        constexpr std::size_t offset_size = 6;

        // Reads the zone at the end of a time: "Z", or an offset from UTC
        // of 00:00 to 23:59 hours before ("-") or after ("+") it. Gives the
        // offset in seconds, the time of the zone less UTC, or nothing for
        // any other text.
        //
        std::optional<std::int64_t> read_zone_offset( const std::string_view zone )
        {
            if ( zone == zone_z )
            {
                return 0;
            }

            const auto hours = read_digits( zone, 1, 2 );
            const auto minutes = read_digits( zone, 4, 2 );
            if ( zone.size() != offset_size || ( zone[0] != '+' && zone[0] != '-' ) || zone[3] != ':' || !hours ||
                 !minutes || *hours > 23 || *minutes > 59 )
            {
                return std::nullopt;
            }

            const std::int64_t offset = *hours * seconds_per_hour + *minutes * seconds_per_minute;

            return zone[0] == '+' ? offset : -offset;
        }
    }  // namespace

    std::string write_utc_time( const UtcTime time )
    {
        const std::int64_t seconds = std::chrono::floor<std::chrono::seconds>( time.time_since_epoch() ).count();
        std::int64_t days = seconds / seconds_per_day;
        std::int64_t second_of_day = seconds % seconds_per_day;
        if ( second_of_day < 0 )
        {
            second_of_day += seconds_per_day;
            --days;
        }
        const Date date = date_from_days( days );

        std::string text;
        append_digits( text, date.year, 4 );
        text += '-';
        append_digits( text, date.month, 2 );
        text += '-';
        append_digits( text, date.day, 2 );
        text += 'T';
        append_digits( text, second_of_day / seconds_per_hour, 2 );
        text += ':';
        append_digits( text, second_of_day % seconds_per_hour / seconds_per_minute, 2 );
        text += ':';
        append_digits( text, second_of_day % seconds_per_minute, 2 );
        text += zone_z;

        return text;
    }

    std::optional<UtcTime> read_utc_time( const std::string_view text )
    {
        const auto year = read_digits( text, 0, 4 );
        const auto month = read_digits( text, 5, 2 );
        const auto day = read_digits( text, 8, 2 );
        const auto hour = read_digits( text, 11, 2 );
        const auto minute = read_digits( text, 14, 2 );
        const auto second = read_digits( text, 17, 2 );
        if ( !year || !month || !day || !hour || !minute || !second || text[4] != '-' || text[7] != '-' ||
             text[10] != 'T' || text[13] != ':' || text[16] != ':' )
        {
            return std::nullopt;
        }

        // The fraction of a second, digits after a dot, then the zone.
        std::size_t place = date_and_time_size;
        if ( place < text.size() && text[place] == '.' )
        {
            const std::size_t first_digit = ++place;
            while ( place < text.size() && text[place] >= '0' && text[place] <= '9' )
            {
                ++place;
            }
            if ( place == first_digit )
            {
                return std::nullopt;
            }
        }
        const std::optional<std::int64_t> offset = read_zone_offset( text.substr( place ) );
        if ( !offset )
        {
            return std::nullopt;
        }

        // A date that does not exist, such as February 30, comes back from
        // its count of days as another date.
        const Date date{ *year, *month, *day };
        const std::int64_t days = days_from_date( date );
        const Date checked = date_from_days( days );
        if ( *month < 1 || *month > 12 || checked.year != date.year || checked.month != date.month ||
             checked.day != date.day || *hour > 23 || *minute > 59 || *second > 59 )
        {
            return std::nullopt;
        }

        // The time of the zone less its offset is the time in UTC:
        // 12:20:30+02:00 is 10:20:30Z.
        const std::int64_t seconds =
            days * seconds_per_day + *hour * seconds_per_hour + *minute * seconds_per_minute + *second - *offset;

        return UtcTime( std::chrono::duration_cast<UtcTime::duration>( std::chrono::seconds( seconds ) ) );
    }
}  // namespace ev_charging::ocpp
