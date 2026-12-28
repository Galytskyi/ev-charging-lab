// Starts and stops the station program for the tests.
//
// On Windows the process gets an environment block of its own in UTF-16:
// the variables of the test, those with the names given replaced, sorted
// by name as Windows keeps them. It starts in a process group of its own,
// so Ctrl+Break can be sent to it alone; it shares the console of the test.
//
// On Linux the process starts with posix_spawn, with the same environment
// built from the variables of the test, and is stopped with SIGTERM.
//

#include "station_process.h"

#include "text/text_windows.h"

#include <thread>
#include <vector>

#ifdef _WIN32
#include <algorithm>
#include <windows.h>
#else
#include <cstring>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;
#endif

namespace ev_charging::test_support
{
#ifdef _WIN32
    namespace
    {
        // The name of an entry "NAME=value" of an environment block. The
        // entries of the current folders of drives start with "=", which
        // belongs to the name.
        //
        std::wstring name_of( const std::wstring& entry )
        {
            const std::size_t equals = entry.find( L'=', 1 );
            return entry.substr( 0, equals );
        }

        // True when two names of variables are the same; Windows does not
        // tell upper and lower case apart in them.
        //
        bool same_name( const std::wstring& left, const std::wstring& right )
        {
            return CompareStringOrdinal(
                       left.c_str(),
                       static_cast<int>( left.size() ),
                       right.c_str(),
                       static_cast<int>( right.size() ),
                       TRUE ) == CSTR_EQUAL;
        }

        // The environment of the test with the variables given, as the
        // block CreateProcessW takes: "NAME=value" entries, each ended by a
        // null, and one more null at the end.
        //
        std::wstring environment_block( const std::map<std::string, std::string>& variables )
        {
            std::vector<std::wstring> entries;
            wchar_t* const current = GetEnvironmentStringsW();
            for ( const wchar_t* entry = current; entry != nullptr && *entry != L'\0'; entry += wcslen( entry ) + 1 )
            {
                entries.emplace_back( entry );
            }
            FreeEnvironmentStringsW( current );

            for ( const auto& [name, value] : variables )
            {
                const std::wstring wide_name = text::utf8_to_utf16( name );
                entries.erase(
                    std::remove_if(
                        entries.begin(),
                        entries.end(),
                        [&wide_name]( const std::wstring& entry )
                        {
                            return same_name( name_of( entry ), wide_name );
                        } ),
                    entries.end() );
                entries.push_back( wide_name + L"=" + text::utf8_to_utf16( value ) );
            }

            std::sort(
                entries.begin(),
                entries.end(),
                []( const std::wstring& left, const std::wstring& right )
                {
                    return CompareStringOrdinal(
                               left.c_str(),
                               static_cast<int>( left.size() ),
                               right.c_str(),
                               static_cast<int>( right.size() ),
                               TRUE ) == CSTR_LESS_THAN;
                } );

            std::wstring block;
            for ( const std::wstring& entry : entries )
            {
                block += entry;
                block += L'\0';
            }
            block += L'\0';

            return block;
        }
    }  // namespace

    StationProcess::StationProcess(
        const std::filesystem::path& program,
        const std::map<std::string, std::string>& variables,
        const std::filesystem::path& output )
    {
        // The handle of the file is inherited, so the program writes to it
        // as its standard output and its standard error.
        SECURITY_ATTRIBUTES inherited{ sizeof( SECURITY_ATTRIBUTES ), nullptr, TRUE };
        const HANDLE file = CreateFileW(
            output.c_str(),
            GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            &inherited,
            CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            nullptr );
        if ( file == INVALID_HANDLE_VALUE )
        {
            return;
        }

        STARTUPINFOW startup{};
        startup.cb = sizeof( startup );
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdOutput = file;
        startup.hStdError = file;

        std::wstring command_line = L"\"" + program.wstring() + L"\"";
        std::wstring environment = environment_block( variables );
        PROCESS_INFORMATION process{};
        running_ = CreateProcessW(
                       program.c_str(),
                       command_line.data(),
                       nullptr,
                       nullptr,
                       TRUE,
                       CREATE_UNICODE_ENVIRONMENT | CREATE_NEW_PROCESS_GROUP,
                       environment.data(),
                       nullptr,
                       &startup,
                       &process ) != FALSE;
        CloseHandle( file );
        if ( running_ )
        {
            CloseHandle( process.hThread );
            process_ = process.hProcess;
            process_id_ = process.dwProcessId;
        }
    }

    StationProcess::~StationProcess()
    {
        kill();
        if ( process_ != nullptr )
        {
            CloseHandle( process_ );
        }
    }

    std::optional<int> StationProcess::stop( const std::chrono::milliseconds time )
    {
        if ( !running_ || !GenerateConsoleCtrlEvent( CTRL_BREAK_EVENT, process_id_ ) )
        {
            kill();
            return std::nullopt;
        }

        const std::optional<int> code = wait( time );
        kill();

        return code;
    }

    std::optional<int> StationProcess::wait( const std::chrono::milliseconds time )
    {
        if ( WaitForSingleObject( process_, static_cast<DWORD>( time.count() ) ) != WAIT_OBJECT_0 )
        {
            return std::nullopt;
        }

        running_ = false;
        DWORD code = 0;
        GetExitCodeProcess( process_, &code );

        return static_cast<int>( code );
    }

    void StationProcess::kill()
    {
        if ( running_ )
        {
            TerminateProcess( process_, 1 );
            WaitForSingleObject( process_, INFINITE );
            running_ = false;
        }
    }
#else
    StationProcess::StationProcess(
        const std::filesystem::path& program,
        const std::map<std::string, std::string>& variables,
        const std::filesystem::path& output )
    {
        std::vector<std::string> entries;
        for ( char** entry = environ; *entry != nullptr; ++entry )
        {
            const std::string text( *entry );
            if ( variables.count( text.substr( 0, text.find( '=' ) ) ) == 0 )
            {
                entries.push_back( text );
            }
        }
        for ( const auto& [name, value] : variables )
        {
            entries.push_back( name + "=" + value );
        }

        std::vector<char*> environment;
        for ( std::string& entry : entries )
        {
            environment.push_back( entry.data() );
        }
        environment.push_back( nullptr );

        std::string program_text = program.string();
        char* const arguments[] = { program_text.data(), nullptr };

        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init( &actions );
        posix_spawn_file_actions_addopen( &actions, 1, output.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600 );
        posix_spawn_file_actions_adddup2( &actions, 1, 2 );
        pid_t process_id = 0;
        running_ =
            posix_spawn( &process_id, program_text.c_str(), &actions, nullptr, arguments, environment.data() ) == 0;
        posix_spawn_file_actions_destroy( &actions );
        process_id_ = process_id;
    }

    StationProcess::~StationProcess()
    {
        kill();
    }

    std::optional<int> StationProcess::stop( const std::chrono::milliseconds time )
    {
        if ( !running_ || ::kill( process_id_, SIGTERM ) != 0 )
        {
            kill();
            return std::nullopt;
        }

        const std::optional<int> code = wait( time );
        kill();

        return code;
    }

    std::optional<int> StationProcess::wait( const std::chrono::milliseconds time )
    {
        const auto end = std::chrono::steady_clock::now() + time;
        while ( std::chrono::steady_clock::now() < end )
        {
            int status = 0;
            if ( waitpid( process_id_, &status, WNOHANG ) == process_id_ )
            {
                running_ = false;
                return WIFEXITED( status ) ? std::optional<int>( WEXITSTATUS( status ) ) : std::nullopt;
            }

            std::this_thread::sleep_for( std::chrono::milliseconds( 50 ) );
        }

        return std::nullopt;
    }

    void StationProcess::kill()
    {
        if ( running_ )
        {
            ::kill( process_id_, SIGKILL );
            int status = 0;
            waitpid( process_id_, &status, 0 );
            running_ = false;
        }
    }
#endif

    bool StationProcess::running() const
    {
        return running_;
    }
}  // namespace ev_charging::test_support
