// Catches the stop signals with the signal handlers of the C library, which
// work the same on Windows and on Linux. On Windows the C library turns
// Ctrl+C into SIGINT and Ctrl+Break into SIGBREAK; other console events,
// such as the closing of the console window, are left to the other console
// handlers of the program.
//
// The handler only sets a flag of the type the language allows a signal
// handler to write, and installs itself again, because on Windows the C
// library gives a signal back to its default handler each time it comes.
//

#include "infrastructure/stop_signal.h"

#include <array>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <utility>

namespace ev_charging::infrastructure
{
    namespace
    {
        // A signal handler may write an atomic flag only when the flag needs
        // no lock.
        //
        static_assert( std::atomic<bool>::is_always_lock_free, "the stop flag must be lock-free" );

        // True when a stop signal came and the watcher thread has not seen
        // it yet.
        //
        std::atomic<bool> stop_signalled{ false };

        // A function that handles a signal, as the C library calls it.
        //
        using SignalHandler = void ( * )( int );

        // The signals that ask the service to stop.
        //
#ifdef _WIN32
        constexpr std::array<int, 2> stop_signals = { SIGINT, SIGBREAK };
#else
        constexpr std::array<int, 2> stop_signals = { SIGINT, SIGTERM };
#endif

        // The handlers the stop signals had before, given back at the end.
        //
        std::array<SignalHandler, stop_signals.size()> previous_handlers{};

        // How often the watcher thread looks at the flag: a stop is seen at
        // most this late, which a person does not notice.
        //
        constexpr std::chrono::milliseconds look_interval( 50 );

        void on_stop_signal( const int signal_number )
        {
            stop_signalled = true;
            std::signal( signal_number, on_stop_signal );
        }
    }  // namespace

    StopSignal::StopSignal( std::function<void()> on_stop ) : on_stop_( std::move( on_stop ) )
    {
        stop_signalled = false;
        for ( std::size_t index = 0; index < stop_signals.size(); ++index )
        {
            previous_handlers[index] = std::signal( stop_signals[index], on_stop_signal );
        }

        watcher_ = std::thread( &StopSignal::watch, this );
    }

    StopSignal::~StopSignal()
    {
        for ( std::size_t index = 0; index < stop_signals.size(); ++index )
        {
            std::signal( stop_signals[index], previous_handlers[index] );
        }

        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            finished_ = true;
        }
        finished_changed_.notify_one();
        watcher_.join();
    }

    void StopSignal::watch()
    {
        std::unique_lock<std::mutex> lock( mutex_ );
        while ( !finished_ )
        {
            finished_changed_.wait_for(
                lock,
                look_interval,
                [this]
                {
                    return finished_;
                } );

            // on_stop runs without the lock, so the destructor is never kept
            // waiting for it longer than the call lasts.
            if ( stop_signalled.exchange( false ) )
            {
                lock.unlock();
                on_stop_();
                lock.lock();
            }
        }
    }
}  // namespace ev_charging::infrastructure
