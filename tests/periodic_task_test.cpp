// Tests the task that runs every period on a thread of its own: it runs
// again and again, and its end stops the thread at once, without waiting
// for the period.
//

#include "infrastructure/periodic_task.h"

#include <atomic>
#include <chrono>
#include <gtest/gtest.h>
#include <thread>

namespace
{
    using ev_charging::infrastructure::PeriodicTask;
    using namespace std::chrono_literals;

    // With a period of 10 ms the task runs three times well within 5 s,
    // and no more once the object has ended.
    //
    TEST( PeriodicTask, RunsTheTaskEveryPeriodUntilItEnds )
    {
        std::atomic<int> runs{ 0 };
        {
            const PeriodicTask task(
                10ms,
                [&runs]()
                {
                    ++runs;
                } );

            const auto deadline = std::chrono::steady_clock::now() + 5s;
            while ( runs < 3 && std::chrono::steady_clock::now() < deadline )
            {
                std::this_thread::sleep_for( 1ms );
            }
            EXPECT_GE( runs, 3 );
        }

        const int runs_at_end = runs;
        std::this_thread::sleep_for( 50ms );
        EXPECT_EQ( runs, runs_at_end );
    }

    // A task with a period of an hour ends at once, without running.
    //
    TEST( PeriodicTask, EndsWithoutWaitingForThePeriod )
    {
        std::atomic<int> runs{ 0 };
        const auto start = std::chrono::steady_clock::now();
        {
            const PeriodicTask task(
                1h,
                [&runs]()
                {
                    ++runs;
                } );
        }

        EXPECT_LT( std::chrono::steady_clock::now() - start, 5s );
        EXPECT_EQ( runs, 0 );
    }
}  // namespace
