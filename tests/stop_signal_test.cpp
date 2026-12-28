// Tests that a stop signal reaches the service: SIGINT, the signal of
// Ctrl+C, calls the function that stops the service, and the signal gets
// its handler back when the service no longer listens for it.
//

#include "infrastructure/stop_signal.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <future>
#include <gtest/gtest.h>

namespace
{
    using ev_charging::infrastructure::StopSignal;

    // How long a test waits for the call; the watcher looks at the signal
    // many times a second, so this is far more than it needs.
    //
    constexpr std::chrono::seconds call_timeout( 5 );

    // A handler of SIGINT that does nothing, to see which handler the
    // signal has.
    //
    void ignore_signal( int )
    {
    }

    // SIGINT calls the function given to StopSignal, on the watcher thread.
    //
    TEST( StopSignal, CallsTheFunctionWhenSigintComes )
    {
        std::promise<void> called;
        std::future<void> call = called.get_future();
        std::atomic<bool> called_before{ false };

        const StopSignal stop_signal(
            [&called, &called_before]()
            {
                if ( !called_before.exchange( true ) )
                {
                    called.set_value();
                }
            } );

        ASSERT_EQ( std::raise( SIGINT ), 0 );
        EXPECT_EQ( call.wait_for( call_timeout ), std::future_status::ready );
    }

    // When the object ends, SIGINT has the handler it had before.
    //
    TEST( StopSignal, GivesSigintBackToItsHandlerAtTheEnd )
    {
        const auto handler_before_test = std::signal( SIGINT, ignore_signal );

        {
            const StopSignal stop_signal( []() {} );
        }

        EXPECT_EQ( std::signal( SIGINT, handler_before_test ), &ignore_signal );
    }
}  // namespace
