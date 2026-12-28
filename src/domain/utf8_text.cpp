// UTF-8 checks by the rules of RFC 3629. A character takes 1 to 4 bytes:
//
//   U+0000   - U+007F     0xxxxxxx
//   U+0080   - U+07FF     110xxxxx 10xxxxxx
//   U+0800   - U+FFFF     1110xxxx 10xxxxxx 10xxxxxx
//   U+10000  - U+10FFFF   11110xxx 10xxxxxx 10xxxxxx 10xxxxxx
//
// The first byte tells the length; every next byte is a continuation byte
// 10xxxxxx. The first continuation byte has a narrower range after some
// first bytes, which is how a character written longer than needed, a
// surrogate or a value above U+10FFFF is refused.
//

#include "domain/utf8_text.h"

namespace ev_charging::domain
{
    namespace
    {
        // The range of continuation bytes: 10xxxxxx.
        //
        constexpr unsigned char lowest_continuation = 0x80;
        constexpr unsigned char highest_continuation = 0xBF;

        // The bytes a character may start with, by the length of the
        // character. 0xC0, 0xC1 and 0xF5 to 0xFF never start one.
        //
        constexpr unsigned char highest_single_byte = 0x7F;
        constexpr unsigned char lowest_two_byte_start = 0xC2;
        constexpr unsigned char lowest_three_byte_start = 0xE0;
        constexpr unsigned char lowest_four_byte_start = 0xF0;
        constexpr unsigned char highest_four_byte_start = 0xF4;

        // The first bytes after which the second byte has a narrower range
        // than any continuation byte, and the edge of that range.
        //
        constexpr unsigned char three_byte_shortest_start = 0xE0;  // Then 0xA0-0xBF: below is too long
        constexpr unsigned char lowest_after_e0 = 0xA0;
        constexpr unsigned char three_byte_surrogate_start = 0xED;  // Then 0x80-0x9F: above are surrogates
        constexpr unsigned char highest_after_ed = 0x9F;
        constexpr unsigned char four_byte_shortest_start = 0xF0;  // Then 0x90-0xBF: below is too long
        constexpr unsigned char lowest_after_f0 = 0x90;
        constexpr unsigned char four_byte_highest_start = 0xF4;  // Then 0x80-0x8F: above is past U+10FFFF
        constexpr unsigned char highest_after_f4 = 0x8F;

        // True when the byte continues a character.
        //
        bool is_continuation( const unsigned char byte )
        {
            return byte >= lowest_continuation && byte <= highest_continuation;
        }

        // The number of bytes of the character that starts with this byte,
        // or 0 when no character starts with it.
        //
        std::size_t character_length( const unsigned char first )
        {
            if ( first <= highest_single_byte )
            {
                return 1;
            }
            if ( first >= lowest_two_byte_start && first < lowest_three_byte_start )
            {
                return 2;
            }
            if ( first >= lowest_three_byte_start && first < lowest_four_byte_start )
            {
                return 3;
            }
            if ( first >= lowest_four_byte_start && first <= highest_four_byte_start )
            {
                return 4;
            }

            return 0;
        }

        // True when the second byte of a character may follow its first.
        //
        bool second_byte_fits( const unsigned char first, const unsigned char second )
        {
            switch ( first )
            {
                case three_byte_shortest_start:
                    return second >= lowest_after_e0 && second <= highest_continuation;
                case three_byte_surrogate_start:
                    return second >= lowest_continuation && second <= highest_after_ed;
                case four_byte_shortest_start:
                    return second >= lowest_after_f0 && second <= highest_continuation;
                case four_byte_highest_start:
                    return second >= lowest_continuation && second <= highest_after_f4;
                default:
                    return is_continuation( second );
            }
        }
    }  // namespace

    bool is_valid_utf8( const std::string_view text )
    {
        std::size_t position = 0;
        while ( position < text.size() )
        {
            const auto first = static_cast<unsigned char>( text[position] );
            const std::size_t length = character_length( first );
            if ( length == 0 || text.size() - position < length )
            {
                return false;
            }

            if ( length > 1 && !second_byte_fits( first, static_cast<unsigned char>( text[position + 1] ) ) )
            {
                return false;
            }

            for ( std::size_t next = 2; next < length; ++next )
            {
                if ( !is_continuation( static_cast<unsigned char>( text[position + next] ) ) )
                {
                    return false;
                }
            }

            position += length;
        }

        return true;
    }

    std::size_t count_characters( const std::string_view text )
    {
        std::size_t characters = 0;
        for ( const char byte : text )
        {
            if ( !is_continuation( static_cast<unsigned char>( byte ) ) )
            {
                ++characters;
            }
        }

        return characters;
    }
}  // namespace ev_charging::domain
