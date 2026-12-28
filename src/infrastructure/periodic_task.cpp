#include "infrastructure/periodic_task.h"

#include <utility>

namespace ev_charging::infrastructure
{
    PeriodicTask::PeriodicTask( const std::chrono::milliseconds period, std::function<void()> task )
        : period_( period ), task_( std::move( task ) ), thread_( &PeriodicTask::run, this )
    {
    }

    PeriodicTask::~PeriodicTask()
    {
        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            stopping_ = true;
        }
        wake_.notify_one();
        thread_.join();
    }

    void PeriodicTask::run()
    {
        std::unique_lock<std::mutex> lock( mutex_ );
        while ( !wake_.wait_for(
            lock,
            period_,
            [this]()
            {
                return stopping_;
            } ) )
        {
            // The task runs without the lock, so the destructor need not
            // wait for the end of a period to ask the thread to stop.
            lock.unlock();
            task_();
            lock.lock();
        }
    }
}  // namespace ev_charging::infrastructure
