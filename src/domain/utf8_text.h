#pragma once

// Checks of UTF-8 text that the rules of the domain need: whether bytes
// are valid UTF-8 at all, and how many characters (Unicode code points)
// the text has, since a limit that people see counts characters and not
// bytes. "Київ" is 4 characters and 8 bytes.
//

#include <cstddef>
#include <string_view>

namespace ev_charging::domain
{
    // True when the bytes are valid UTF-8: every character is written in
    // the shortest form, lies between U+0000 and U+10FFFF and is not a
    // UTF-16 surrogate (U+D800 to U+DFFF). Empty text is valid.
    //
    bool is_valid_utf8( std::string_view text );

    // The number of characters in valid UTF-8 text: every byte that does
    // not continue a character starts one. For text that is not valid the
    // number has no meaning; check it with is_valid_utf8 first.
    //
    std::size_t count_characters( std::string_view text );
}  // namespace ev_charging::domain
