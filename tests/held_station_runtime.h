#pragma once

// A station runtime for the tests that stop stations: it starts no
// program, and its stop stands for the end of one.
//
//   stop( id )   writes down the id and the state of the station in the
//                list at that moment; waits while the test holds the
//                runtime, as a program that takes its time to end; throws
//                when the test made it fail, as a runtime whose program
//                cannot be ended
//

#include "application/station_list.h"
#include "application/station_runtime.h"
#include "domain/station_state.h"

#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ev_charging::test_support
{
    // A runtime that starts nothing and stops as the top of this file
    // says. The list must outlive it.
    //
    class HeldStationRuntime final : public application::IStationRuntime
    {
    public:
        explicit HeldStationRuntime( const application::StationList& stations ) : stations_( stations )
        {
        }

        void start( const application::StationToStart& ) override
        {
        }

        void stop( const std::string_view station_id ) override
        {
            std::unique_lock<std::mutex> lock( mutex_ );
            const auto station = stations_.find( station_id );
            stops_.push_back( { std::string( station_id ), station ? std::optional( station->state ) : std::nullopt } );
            changed_.notify_all();
            changed_.wait(
                lock,
                [this]
                {
                    return !held_;
                } );
            if ( failing_ )
            {
                throw application::StationRuntimeError(
                    "the program of " + std::string( station_id ) + " cannot be ended" );
            }
        }

        // Makes stop wait until let_go.
        //
        void hold()
        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            held_ = true;
        }

        // Lets every stop that waits, and every later one, go on.
        //
        void let_go()
        {
            {
                const std::lock_guard<std::mutex> lock( mutex_ );
                held_ = false;
            }
            changed_.notify_all();
        }

        // Makes every later stop fail.
        //
        void fail()
        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            failing_ = true;
        }

        // Waits until stop has been called the given number of times.
        //
        void wait_for_stops( const std::size_t count )
        {
            std::unique_lock<std::mutex> lock( mutex_ );
            changed_.wait(
                lock,
                [this, count]
                {
                    return stops_.size() >= count;
                } );
        }

        // One call of stop: the id and the state of the station then.
        //
        struct Stop
        {
            std::string station_id;
            std::optional<domain::StationState> state;
        };

        std::vector<Stop> stops()
        {
            const std::lock_guard<std::mutex> lock( mutex_ );
            return stops_;
        }

    private:
        const application::StationList& stations_;
        std::mutex mutex_;
        std::condition_variable changed_;
        bool held_ = false;
        bool failing_ = false;
        std::vector<Stop> stops_;
    };
}  // namespace ev_charging::test_support
