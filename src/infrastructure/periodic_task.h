#pragma once

// A task that runs again and again on a thread of its own, once every
// period, for as long as the object lives: the check of the timeouts of
// the stations runs this way, apart from the threads that answer
// requests.
//
//   PeriodicTask( 1 s, task )
//       thread: wait 1 s, task(), wait 1 s, task() ...
//   ~PeriodicTask
//       wakes the thread, which ends without running the task again,
//       and waits for it
//

#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>

namespace ev_charging::infrastructure
{
    // Runs a task every period until the object ends.
    //
    class PeriodicTask
    {
    public:
        // Starts the thread. The task runs first one period after the
        // start. It must not throw.
        //
        PeriodicTask( std::chrono::milliseconds period, std::function<void()> task );

        // Stops the thread and waits for it; a task that runs at that
        // moment finishes first.
        //
        ~PeriodicTask();

        PeriodicTask( const PeriodicTask& ) = delete;
        PeriodicTask& operator=( const PeriodicTask& ) = delete;

    private:
        // The loop of the thread.
        //
        void run();

        const std::chrono::milliseconds period_;
        const std::function<void()> task_;
        std::mutex mutex_;              // Guards stopping_
        std::condition_variable wake_;  // Wakes the thread when stopping_ is set
        bool stopping_ = false;
        std::thread thread_;  // Started last, once every other member is ready
    };
}  // namespace ev_charging::infrastructure
