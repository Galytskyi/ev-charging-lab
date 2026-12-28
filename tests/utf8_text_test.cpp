// Tests the UTF-8 checks of the domain: valid text of several languages
// and a character outside the Basic Multilingual Plane pass, and every
// kind of broken byte sequence is refused; characters are counted, not
// bytes.
//

#include "domain/utf8_text.h"

#include <gtest/gtest.h>
#include <string>

namespace
{
    using ev_charging::domain::count_characters;
    using ev_charging::domain::is_valid_utf8;

    // Text in ASCII, Ukrainian, Russian and French, and an emoji of four
    // bytes, is valid; empty text is valid too.
    //
    TEST( Utf8Text, TakesTextOfAnyLanguage )
    {
        EXPECT_TRUE( is_valid_utf8( "" ) );
        EXPECT_TRUE( is_valid_utf8( "station-01" ) );
        EXPECT_TRUE( is_valid_utf8( "Київ, вулиця Хрещатик" ) );
        EXPECT_TRUE( is_valid_utf8( "Москва" ) );
        EXPECT_TRUE( is_valid_utf8( "Borne à côté de l'église" ) );
        EXPECT_TRUE( is_valid_utf8( "\U0001F50C" ) );
    }

    // A byte that cannot start a character, a continuation byte alone and
    // a character cut at the end of the text are refused.
    //
    TEST( Utf8Text, RefusesBrokenSequences )
    {
        EXPECT_FALSE( is_valid_utf8( "\xFF" ) );
        EXPECT_FALSE( is_valid_utf8( "a\x80"
                                     "b" ) );
        EXPECT_FALSE( is_valid_utf8( "\xD0" ) );
        EXPECT_FALSE( is_valid_utf8( "\xE2\x82" ) );
        EXPECT_FALSE( is_valid_utf8( "\xD0\x41" ) );
    }

    // A character written longer than needed, a UTF-16 surrogate and a
    // value above U+10FFFF are refused, and the edges next to them pass.
    //
    TEST( Utf8Text, RefusesOverlongFormsSurrogatesAndValuesPastTheLast )
    {
        EXPECT_FALSE( is_valid_utf8( "\xC0\xAF" ) );
        EXPECT_FALSE( is_valid_utf8( "\xE0\x80\xAF" ) );
        EXPECT_FALSE( is_valid_utf8( "\xF0\x80\x80\xAF" ) );
        EXPECT_FALSE( is_valid_utf8( "\xED\xA0\x80" ) );
        EXPECT_FALSE( is_valid_utf8( "\xF4\x90\x80\x80" ) );

        EXPECT_TRUE( is_valid_utf8( "\xE0\xA0\x80" ) );
        EXPECT_TRUE( is_valid_utf8( "\xED\x9F\xBF" ) );
        EXPECT_TRUE( is_valid_utf8( "\xF4\x8F\xBF\xBF" ) );
    }

    // Characters are counted, whatever the number of their bytes.
    //
    TEST( Utf8Text, CountsCharactersAndNotBytes )
    {
        EXPECT_EQ( count_characters( "" ), 0U );
        EXPECT_EQ( count_characters( "abc" ), 3U );
        EXPECT_EQ( count_characters( "Київ" ), 4U );
        EXPECT_EQ( count_characters( "église" ), 6U );
        EXPECT_EQ( count_characters( "a\U0001F50Cb" ), 3U );
    }
}  // namespace
