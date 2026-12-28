#pragma once

// Runs a program with a list of arguments, never through a shell: each
// argument reaches the program as one value, whatever characters it holds,
// so no text of a request can become an option or shell syntax.
//
//   Command{ "podman", { "run", "-d", ... }, environment, output file }
//      |  Windows: CreateProcessW; the arguments are quoted into one
//      |           command line the way the C runtime of the program
//      |           splits it again, the environment is a UTF-16 block
//      |  Linux:   posix_spawnp with the arguments as they are
//      v
//   ChildProcess: wait for it, or end it
//
// The program gets only the environment the command gives, and only its
// standard output and its errors, which go to the output file: no other
// handle or variable of the service.
//

#include <chrono>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ev_charging::infrastructure
{
    // Environment variables as pairs of a name and a value, in UTF-8.
    //
    using EnvironmentVariables = std::vector<std::pair<std::string, std::string>>;

    // A program to run and what it gets.
    //
    struct Command
    {
        std::string program;                 // UTF-8: a path, or a name alone that is looked up in PATH
        std::vector<std::string> arguments;  // UTF-8, after the program; each one reaches it as one value
        EnvironmentVariables environment;    // The whole environment of the program
        std::filesystem::path output_file;   // Gets the output and the errors; empty: they are dropped
        bool append_output = false;          // Adds to the output file instead of starting it anew
        std::filesystem::path folder;        // The current folder of the program; empty: that of the service
    };

    // The program could not be started, waited for or ended. what() is for
    // the log of the service: what failed and why. It names the program,
    // never its arguments or its environment, which may hold secrets.
    //
    class CommandError : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    // A started program. Its end does not end the program: the program
    // runs on until it ends itself or terminate() ends it. On Linux a
    // program that ended is collected by wait(), so the owner waits for
    // every program it started.
    //
    class ChildProcess
    {
    public:
        ChildProcess() = default;
        ~ChildProcess();

        ChildProcess( ChildProcess&& other ) noexcept;
        ChildProcess& operator=( ChildProcess&& other ) noexcept;
        ChildProcess( const ChildProcess& ) = delete;
        ChildProcess& operator=( const ChildProcess& ) = delete;

        // The process id the system gave the program, for the log.
        //
        unsigned long id() const
        {
            return id_;
        }

        // Waits until the program ends and gives its exit code; on Linux a
        // program ended by a signal gives 128 plus the number of the
        // signal, as a shell does. Throws CommandError when there is no
        // program or the wait fails.
        //
        int wait();

        // Waits at most the given time; gives the exit code when the
        // program has ended, nothing when it still runs.
        //
        std::optional<int> wait_for( std::chrono::milliseconds time );

        // Ends the program at once, without waiting for it. A program
        // that has ended already is left alone.
        //
        void terminate();

    private:
        friend ChildProcess start_command( const Command& command, void* windows_job );

        void* handle_ = nullptr;        // Windows: the handle of the process
        unsigned long id_ = 0;          // The process id; 0 when there is no program
        std::optional<int> exit_code_;  // Linux: the exit code once the program is collected
    };

    // Starts the program and returns at once. On Windows the program may be
    // put in a job object, given by its handle, before it runs any code;
    // other systems ignore it. Throws CommandError when an argument or a
    // variable cannot be passed (it holds a null character, or a name
    // holds "="), or when the output file or the program cannot be made.
    //
    ChildProcess start_command( const Command& command, void* windows_job = nullptr );

    // Runs the program to its end and gives its exit code. Throws
    // CommandError as start_command does.
    //
    int run_command( const Command& command );

    // The environment variables of the service itself, for a program that
    // needs them, for example the container command, which finds its own
    // settings there. A variable that is not valid text is left out.
    //
    EnvironmentVariables environment_of_service();

    // The command line Windows gives the program: the program in quotes,
    // and each argument after a space, in quotes when it is empty or holds
    // a space, a tab, a line break or a quote, with the backslashes before
    // a quote doubled, so that the C runtime of the program gives back the
    // same arguments. Throws CommandError when the program holds a quote,
    // which no command line can carry.
    //
    std::string windows_command_line( std::string_view program, const std::vector<std::string>& arguments );
}  // namespace ev_charging::infrastructure
