// Tests the conversion of text between UTF-8 and UTF-16 on Windows: letters
// of Ukrainian, Russian and French and an emoji, a character outside the
// Basic Multilingual Plane that takes two UTF-16 units, keep their values
// both ways, and text that is not valid is refused.
//
// The conversion exists only on Windows, so on Linux this file holds no
// tests.
//

#ifdef _WIN32

#include "text/text_windows.h"

#include <gtest/gtest.h>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
    // The same text in both forms. The compiler reads this file as UTF-8
    // and keeps narrow literals in UTF-8, wide literals in UTF-16.
    //
    const std::string sample_utf8 = "Київ Подъезд Crème 🔌";
    const std::wstring sample_utf16 = L"Київ Подъезд Crème 🔌";

    // UTF-8 becomes the same characters in UTF-16.
    //
    TEST( TextConversion, TurnsUtf8IntoUtf16 )
    {
        EXPECT_EQ( ev_charging::text::utf8_to_utf16( sample_utf8 ), sample_utf16 );
    }

    // UTF-16 becomes the same characters in UTF-8.
    //
    TEST( TextConversion, TurnsUtf16IntoUtf8 )
    {
        EXPECT_EQ( ev_charging::text::utf16_to_utf8( sample_utf16 ), sample_utf8 );
    }

    // Text converted to UTF-16 and back is the text it was.
    //
    TEST( TextConversion, GivesBackTheSameTextAfterTheRoundTrip )
    {
        using namespace ev_charging::text;

        EXPECT_EQ( utf16_to_utf8( utf8_to_utf16( sample_utf8 ) ), sample_utf8 );
    }

    // The plug emoji is one character outside the Basic Multilingual Plane:
    // four bytes in UTF-8, a surrogate pair in UTF-16.
    //
    TEST( TextConversion, KeepsACharacterOutsideTheBasicPlaneAsASurrogatePair )
    {
        const std::wstring plug = ev_charging::text::utf8_to_utf16( "🔌" );

        ASSERT_EQ( plug.size(), 2U );
        EXPECT_EQ( plug[0], wchar_t( 0xD83D ) );
        EXPECT_EQ( plug[1], wchar_t( 0xDD0C ) );
    }

    // Empty text stays empty both ways.
    //
    TEST( TextConversion, KeepsEmptyTextEmpty )
    {
        EXPECT_EQ( ev_charging::text::utf8_to_utf16( "" ), std::wstring() );
        EXPECT_EQ( ev_charging::text::utf16_to_utf8( L"" ), std::string() );
    }

    // A lead byte of a two-byte character followed by an ASCII letter is
    // not UTF-8; it is refused, not replaced. The byte 0xC3 starts "è",
    // whose second byte is missing here.
    //
    TEST( TextConversion, RefusesTextThatIsNotUtf8 )
    {
        const std::string broken = std::string( "Cr" ) + '\xC3' + "me";

        EXPECT_THROW( ev_charging::text::utf8_to_utf16( broken ), std::range_error );
    }

    // The first half of a surrogate pair without its second half has no
    // form in UTF-8; it is refused.
    //
    TEST( TextConversion, RefusesHalfOfASurrogatePair )
    {
        const std::wstring half_pair( 1, wchar_t( 0xD83D ) );

        EXPECT_THROW( ev_charging::text::utf16_to_utf8( half_pair ), std::range_error );
    }

    // The command line that wmain receives becomes one UTF-8 string for
    // each argument, the program itself first.
    //
    TEST( TextConversion, TurnsTheCommandLineIntoUtf8Arguments )
    {
        const wchar_t* const command_line[] = { L"ev-charging-service.exe", L"--version", sample_utf16.c_str() };
        const std::vector<std::string> expected = { "ev-charging-service.exe", "--version", sample_utf8 };

        EXPECT_EQ(
            ev_charging::text::arguments_to_utf8( static_cast<int>( std::size( command_line ) ), command_line ),
            expected );
    }
}  // namespace

#endif
