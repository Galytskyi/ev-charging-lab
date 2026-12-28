// Catches the stop requests of the system and keeps them in one flag.
//
// On Windows a console control handler gets every event of the console,
// on a thread that Windows makes for it. Ctrl+C and Ctrl+Break only set the
// flag, and the program goes on until the station sees it. On the closing
// of the console, a log-off or a shutdown, Windows ends the process as soon
// as the handler returns, so the handler sets the flag and waits: the
// station stops, main returns, and the process exits with code 0 while the
// handler still waits.
//
// On Linux the signal handlers of the C library set the flag; a handler of
// a signal may do nothing more.
//

#include "stop_request.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#endif

namespace ev_charging::station
{
    namespace
    {
        // A signal handler may write an atomic flag only when the flag needs
        // no lock.
        //
        static_assert( std::atomic<bool>::is_always_lock_free, "the stop flag must be lock-free" );

        // True when a stop was asked for.
        //
        std::atomic<bool> stop_requested{ false };

        // How often wait looks at the flag: a stop is seen at most this
        // late, which a person does not notice.
        //
        constexpr std::chrono::milliseconds look_interval( 50 );

#ifdef _WIN32
        // How long the handler of the closing of the console waits for the
        // program to end. Windows gives a program about 5 seconds before it
        // ends it by force; the station needs far less.
        //
        constexpr DWORD close_wait_milliseconds = 4500;

        BOOL WINAPI on_console_event( const DWORD event )
        {
            stop_requested = true;
            if ( event == CTRL_CLOSE_EVENT || event == CTRL_LOGOFF_EVENT || event == CTRL_SHUTDOWN_EVENT )
            {
                Sleep( close_wait_milliseconds );
            }

            return TRUE;
        }
#else
        // The signals that ask the station to stop, and the handlers they
        // had before.
        //
        using SignalHandler = void ( * )( int );
        constexpr std::array<int, 2> stop_signals = { SIGINT, SIGTERM };
        std::array<SignalHandler, stop_signals.size()> previous_handlers{};

        void on_stop_signal( int )
        {
            stop_requested = true;
        }
#endif
    }  // namespace

    StopRequest::StopRequest()
    {
        stop_requested = false;
#ifdef _WIN32
        SetConsoleCtrlHandler( on_console_event, TRUE );
#else
        for ( std::size_t index = 0; index < stop_signals.size(); ++index )
        {
            previous_handlers[index] = std::signal( stop_signals[index], on_stop_signal );
        }
#endif
    }

    StopRequest::~StopRequest()
    {
#ifdef _WIN32
        SetConsoleCtrlHandler( on_console_event, FALSE );
#else
        for ( std::size_t index = 0; index < stop_signals.size(); ++index )
        {
            std::signal( stop_signals[index], previous_handlers[index] );
        }
#endif
    }

    bool StopRequest::requested() const
    {
        return stop_requested;
    }

    bool StopRequest::wait( const std::chrono::milliseconds time ) const
    {
        const auto end = std::chrono::steady_clock::now() + time;
        while ( !stop_requested )
        {
            const auto now = std::chrono::steady_clock::now();
            if ( now >= end )
            {
                return false;
            }

            std::this_thread::sleep_for( std::min<std::chrono::steady_clock::duration>( end - now, look_interval ) );
        }

        return true;
    }
}  // namespace ev_charging::station
