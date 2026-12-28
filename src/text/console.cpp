// Switches the output code page of the Windows console to UTF-8 and puts
// the old one back.
//
// The old code page is kept in one atomic variable, because it is put back
// from two places that may run on different threads: the destructor, when
// the program ends normally, and the console control handler, which Windows
// calls on a thread of its own when the console stops the program. Whoever
// comes first takes the value and leaves zero, so the code page is put back
// once.
//
// On Linux the class does nothing.
//

#include "text/console.h"

#ifdef _WIN32
#include <atomic>
#include <windows.h>
#endif

namespace ev_charging::text
{
#ifdef _WIN32
    namespace
    {
        // The output code page the console had before the service changed
        // it; zero while there is nothing to put back.
        //
        std::atomic<UINT> saved_code_page{ 0 };

        // Puts the saved code page back, if it was not put back yet.
        //
        void restore_code_page()
        {
            const UINT code_page = saved_code_page.exchange( 0 );
            if ( code_page != 0 )
            {
                SetConsoleOutputCP( code_page );
            }
        }

        // Called by Windows on Ctrl+C, Ctrl+Break, the closing of the
        // console, a log-off or a shutdown. It puts the code page back and
        // answers FALSE, so the next handler, in the end the default one
        // that ends the process, still runs.
        //
        BOOL WINAPI restore_on_console_event( DWORD )
        {
            restore_code_page();

            return FALSE;
        }
    }  // namespace

    Utf8Console::Utf8Console()
    {
        // Zero means the process has no console: nothing to change.
        const UINT code_page = GetConsoleOutputCP();
        if ( code_page == 0 )
        {
            return;
        }

        saved_code_page = code_page;
        SetConsoleCtrlHandler( restore_on_console_event, TRUE );
        SetConsoleOutputCP( CP_UTF8 );
    }

    Utf8Console::~Utf8Console()
    {
        SetConsoleCtrlHandler( restore_on_console_event, FALSE );
        restore_code_page();
    }
#else
    Utf8Console::Utf8Console() = default;

    Utf8Console::~Utf8Console() = default;
#endif
}  // namespace ev_charging::text
