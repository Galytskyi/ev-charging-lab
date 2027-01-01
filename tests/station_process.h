#pragma once

// The station program, ev-charging-station, started by a test as a process of
// its own, with environment variables of its own and its output in a file.
//
//   test --> StationProcess( program, variables, output file )
//                 |  the environment of the test, plus the variables
//                 v
//            ev-charging-station  --> its output, line by line, in the file
//
// The process is stopped as a person stops it: Ctrl+Break on Windows,
// SIGTERM on Linux. A process that is still there when the object ends is
// ended by force.
//

#include <chrono>
#include <filesystem>
#include <map>
#include <optional>
#include <string>

namespace ev_charging::test_support
{
    class StationProcess
    {
    public:
        // Starts the program with the variables, in UTF-8, added to the
        // environment of the test; its output and its errors go to the
        // file. running() tells whether it started.
        //
        StationProcess(
            const std::filesystem::path& program,
            const std::map<std::string, std::string>& variables,
            const std::filesystem::path& output );

        ~StationProcess();

        StationProcess( const StationProcess& ) = delete;
        StationProcess& operator=( const StationProcess& ) = delete;

        // True from the start of the process until it ends or is
        // stopped.
        //
        bool running() const;

        // Asks the program to stop and waits for it for at most the time
        // given. Gives its exit code, or nothing when it did not end in
        // time or the stop could not be sent; then it is ended by force.
        //
        std::optional<int> stop( std::chrono::milliseconds time );

        // Waits for the process to end by itself for at most the time
        // given and gives its exit code, or nothing when it still runs.
        //
        std::optional<int> wait( std::chrono::milliseconds time );

    private:
        // Ends the process by force when it is still there.
        //
        void kill();

#ifdef _WIN32
        void* process_ = nullptr;  // The handle of the process
        unsigned long process_id_ = 0;
#else
        int process_id_ = 0;
#endif
        bool running_ = false;
    };
}  // namespace ev_charging::test_support
