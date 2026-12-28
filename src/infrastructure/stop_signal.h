#pragma once

// Tells the service when a person or the system asks it to stop: Ctrl+C
// and Ctrl+Break in a console on Windows, SIGINT (Ctrl+C) and SIGTERM (the
// signal of "kill" and of a container tool that stops a container) on
// Linux.
//
//   signal --> handler: sets a flag --> watcher thread --> on_stop()
//
// A signal handler may do almost nothing safely, so it only sets a flag.
// A thread of this class looks at the flag and calls on_stop on its own
// thread, where any code may run and take its time: the service stops
// its stations there, and then asks its server to stop.
//

#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>

namespace ev_charging::infrastructure
{
    class StopSignal
    {
    public:
        // Starts to catch the stop signals. on_stop is called on a thread of
        // this object once for every stop signal that comes while the object
        // lives. Make one object at a time.
        //
        explicit StopSignal( std::function<void()> on_stop );

        // Gives the stop signals back to the handlers they had before and
        // ends the thread.
        //
        ~StopSignal();

        StopSignal( const StopSignal& ) = delete;
        StopSignal& operator=( const StopSignal& ) = delete;

    private:
        // The loop of the watcher thread.
        //
        void watch();

        std::function<void()> on_stop_;
        std::mutex mutex_;
        std::condition_variable finished_changed_;
        bool finished_ = false;  // True when the destructor asks the thread to end
        std::thread watcher_;
    };
}  // namespace ev_charging::infrastructure
