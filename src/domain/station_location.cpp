#include "domain/station_location.h"

#include "domain/utf8_text.h"

namespace ev_charging::domain
{
    namespace
    {
        // The edges of the control characters. Those below U+0080 are one
        // byte of UTF-8; U+0080 to U+009F are the bytes 0xC2 0x80 to
        // 0xC2 0x9F.
        //
        constexpr unsigned char first_printable = 0x20;
        constexpr unsigned char delete_character = 0x7F;
        constexpr unsigned char c1_first_byte = 0xC2;
        constexpr unsigned char c1_lowest_second_byte = 0x80;
        constexpr unsigned char c1_highest_second_byte = 0x9F;

        // True when the value lies from lowest to highest. A comparison
        // with NaN is false, so NaN lies in no range.
        //
        bool in_range( const double value, const double lowest, const double highest )
        {
            return value >= lowest && value <= highest;
        }
    }  // namespace

    LocationProblem check_location( const StationLocation& location )
    {
        if ( !in_range( location.latitude, lowest_latitude, highest_latitude ) )
        {
            return LocationProblem::latitude_out_of_range;
        }

        if ( !in_range( location.longitude, lowest_longitude, highest_longitude ) )
        {
            return LocationProblem::longitude_out_of_range;
        }

        if ( !location.address )
        {
            return LocationProblem::none;
        }

        const std::string& address = *location.address;
        if ( !is_valid_utf8( address ) )
        {
            return LocationProblem::address_not_utf8;
        }

        // The limit counts characters: "Київ" is 4 characters and 8 bytes.
        if ( count_characters( address ) > longest_address )
        {
            return LocationProblem::address_too_long;
        }

        if ( has_control_character( address ) )
        {
            return LocationProblem::address_has_control;
        }

        return LocationProblem::none;
    }

    bool has_control_character( const std::string_view text )
    {
        for ( std::size_t position = 0; position < text.size(); ++position )
        {
            const auto byte = static_cast<unsigned char>( text[position] );
            if ( byte < first_printable || byte == delete_character )
            {
                return true;
            }

            // In valid UTF-8 the byte 0xC2 always starts a character, so
            // the byte after it is its second byte.
            if ( byte == c1_first_byte && position + 1 < text.size() )
            {
                const auto second = static_cast<unsigned char>( text[position + 1] );
                if ( second >= c1_lowest_second_byte && second <= c1_highest_second_byte )
                {
                    return true;
                }
            }
        }

        return false;
    }
}  // namespace ev_charging::domain
