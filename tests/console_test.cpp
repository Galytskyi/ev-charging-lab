// Tests that the console is in UTF-8 while a Utf8Console lives and gets its
// own code page back when it ends.
//
// The console is shared with the shell that started the tests, so the test
// gives it a known code page first and puts the original one back at the
// end. A test program without a console has nothing to check and skips the
// test. On Linux the class does nothing, so this file holds no tests there.
//

#ifdef _WIN32

#include "text/console.h"

#include <gtest/gtest.h>
#include <windows.h>

namespace
{
    // Windows-1252, the code page of Western Europe: a code page that is
    // not UTF-8, so the test sees the change.
    //
    constexpr UINT western_code_page = 1252;

    // While the object lives the console is in UTF-8; after it, the code
    // page it had is back.
    //
    TEST( Utf8Console, UsesUtf8WhileItLivesAndRestoresTheCodePage )
    {
        const UINT original_code_page = GetConsoleOutputCP();
        if ( original_code_page == 0 )
        {
            GTEST_SKIP() << "the test program has no console";
        }

        ASSERT_TRUE( SetConsoleOutputCP( western_code_page ) );
        UINT code_page_inside = 0;
        {
            const ev_charging::text::Utf8Console console;
            code_page_inside = GetConsoleOutputCP();
        }

        const UINT code_page_after = GetConsoleOutputCP();
        SetConsoleOutputCP( original_code_page );

        EXPECT_EQ( code_page_inside, static_cast<UINT>( CP_UTF8 ) );
        EXPECT_EQ( code_page_after, western_code_page );
    }
}  // namespace

#endif
