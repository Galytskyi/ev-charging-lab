#include "infrastructure/command.h"

#include "infrastructure/paths.h"

#include <thread>
#include <utility>

#ifdef _WIN32
#include "text/text_windows.h"

#include <algorithm>
#include <cwchar>
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

// The environment of the process, which the C library keeps.
extern char** environ;
#endif

namespace ev_charging::infrastructure
{
    namespace
    {
        // Refuses a value that no argument or variable can carry: the
        // system ends each of them at a null character.
        //
        void check_no_null( const std::string_view value, const std::string& what )
        {
            if ( value.find( '\0' ) != std::string_view::npos )
            {
                throw CommandError( what + " holds a null character and cannot be passed" );
            }
        }

        // Refuses what cannot be passed to a program: a null character in
        // an argument, a name or a value, and a variable name that is empty
        // or holds "=", which ends the name. A name of Windows may start
        // with "=" (the system keeps the current folders of the drives so).
        //
        void check_command( const Command& command )
        {
            check_no_null( command.program, "the program" );
            for ( const std::string& argument : command.arguments )
            {
                check_no_null( argument, "an argument of " + command.program );
            }

            for ( const auto& [name, value] : command.environment )
            {
                if ( name.empty() || name.find( '=', 1 ) != std::string::npos )
                {
                    throw CommandError( "a variable for " + command.program + " has a name that cannot be passed" );
                }
                check_no_null( name, "a variable name for " + command.program );
                check_no_null( value, "the variable " + name + " for " + command.program );
            }
        }

        // Splits "NAME=value" into the name and the value; a name of
        // Windows may start with "=", so the search starts after the first
        // character. Gives nothing for an entry without "=".
        //
        std::optional<std::pair<std::string, std::string>> split_variable( const std::string_view entry )
        {
            const std::size_t equals = entry.find( '=', 1 );
            if ( equals == std::string_view::npos )
            {
                return std::nullopt;
            }

            return std::make_pair(
                std::string( entry.substr( 0, equals ) ), std::string( entry.substr( equals + 1 ) ) );
        }

        // How often wait_for looks whether the program has ended, on Linux.
        //
        constexpr std::chrono::milliseconds wait_step( 10 );
    }  // namespace

    std::string windows_command_line( const std::string_view program, const std::vector<std::string>& arguments )
    {
        if ( program.find( '"' ) != std::string_view::npos )
        {
            throw CommandError( "the program " + std::string( program ) + " holds a quote" );
        }

        std::string line = "\"" + std::string( program ) + "\"";
        for ( const std::string& argument : arguments )
        {
            line += ' ';
            if ( !argument.empty() && argument.find_first_of( " \t\n\v\"" ) == std::string::npos )
            {
                line += argument;
                continue;
            }

            // In quotes, backslashes are plain characters, except before a
            // quote: there each one is doubled, and the quote itself gets
            // one more, so it stays a character of the argument. The closing
            // quote follows the backslashes at the end, so those are doubled
            // too.
            line += '"';
            std::size_t backslashes = 0;
            for ( const char character : argument )
            {
                if ( character == '\\' )
                {
                    ++backslashes;
                    continue;
                }

                line.append( character == '"' ? backslashes * 2 + 1 : backslashes, '\\' );
                line += character;
                backslashes = 0;
            }
            line.append( backslashes * 2, '\\' );
            line += '"';
        }

        return line;
    }

    int run_command( const Command& command )
    {
        ChildProcess process = start_command( command );
        return process.wait();
    }

    ChildProcess::ChildProcess( ChildProcess&& other ) noexcept
        : handle_( std::exchange( other.handle_, nullptr ) ), id_( std::exchange( other.id_, 0 ) ),
          exit_code_( std::exchange( other.exit_code_, std::nullopt ) )
    {
    }

    ChildProcess& ChildProcess::operator=( ChildProcess&& other ) noexcept
    {
        if ( this != &other )
        {
            ChildProcess old( std::move( *this ) );
            handle_ = std::exchange( other.handle_, nullptr );
            id_ = std::exchange( other.id_, 0 );
            exit_code_ = std::exchange( other.exit_code_, std::nullopt );
        }

        return *this;
    }

    int ChildProcess::wait()
    {
        while ( true )
        {
            const std::optional<int> code = wait_for( std::chrono::hours( 1 ) );
            if ( code )
            {
                return *code;
            }
        }
    }

#ifdef _WIN32
    namespace
    {
        // The message of Windows for an error code, in UTF-8, with the
        // code: "The system cannot find the file specified. (error 2)".
        //
        std::string windows_error_text( const DWORD code )
        {
            wchar_t* buffer = nullptr;
            const DWORD length = FormatMessageW(
                FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                nullptr,
                code,
                0,
                reinterpret_cast<wchar_t*>( &buffer ),
                0,
                nullptr );
            std::wstring message( buffer, length );
            LocalFree( buffer );

            // The message of Windows ends with a line break.
            while ( !message.empty() && ( message.back() == L'\n' || message.back() == L'\r' ) )
            {
                message.pop_back();
            }

            return text::utf16_to_utf8( message ) + " (error " + std::to_string( code ) + ")";
        }

        // The error of a failed Windows call: what was done and what
        // Windows said. The caller takes the code from GetLastError before
        // it builds the text of the action, since that may call Windows
        // again.
        //
        CommandError windows_failure( const std::string& action, const DWORD code )
        {
            return CommandError( action + ": " + windows_error_text( code ) );
        }

        // The environment block CreateProcessW takes, in UTF-16: one
        // "NAME=value" entry for each variable, each ended by a null, one
        // more null at the end, and the entries sorted by name without
        // regard to case, as Windows keeps them.
        //
        std::wstring environment_block( const EnvironmentVariables& variables )
        {
            std::vector<std::pair<std::wstring, std::wstring>> wide;
            for ( const auto& [name, value] : variables )
            {
                wide.emplace_back( text::utf8_to_utf16( name ), text::utf8_to_utf16( value ) );
            }

            std::sort(
                wide.begin(),
                wide.end(),
                []( const auto& left, const auto& right )
                {
                    return CompareStringOrdinal(
                               left.first.c_str(),
                               static_cast<int>( left.first.size() ),
                               right.first.c_str(),
                               static_cast<int>( right.first.size() ),
                               TRUE ) == CSTR_LESS_THAN;
                } );

            std::wstring block;
            for ( const auto& [name, value] : wide )
            {
                block += name + L"=" + value;
                block += L'\0';
            }

            // An empty block still needs two nulls.
            if ( block.empty() )
            {
                block += L'\0';
            }
            block += L'\0';

            return block;
        }

        // A handle that is closed when the object ends.
        //
        class OwnedHandle
        {
        public:
            explicit OwnedHandle( const HANDLE handle ) : handle_( handle )
            {
            }

            ~OwnedHandle()
            {
                if ( handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE )
                {
                    CloseHandle( handle_ );
                }
            }

            OwnedHandle( const OwnedHandle& ) = delete;
            OwnedHandle& operator=( const OwnedHandle& ) = delete;

            HANDLE get() const
            {
                return handle_;
            }

            // Gives the handle away: the object no longer closes it.
            //
            HANDLE release()
            {
                return std::exchange( handle_, nullptr );
            }

        private:
            HANDLE handle_;
        };

        // The list of attributes of a new process that names the only
        // handle it inherits. Without it a process inherits every handle
        // of the service that may be inherited, such as its sockets.
        //
        class InheritedHandleList
        {
        public:
            explicit InheritedHandleList( const HANDLE handle ) : handle_( handle )
            {
                SIZE_T size = 0;
                InitializeProcThreadAttributeList( nullptr, 1, 0, &size );
                buffer_.resize( size );
                if ( !InitializeProcThreadAttributeList( list(), 1, 0, &size ) )
                {
                    throw windows_failure( "the attributes of a new process cannot be made", GetLastError() );
                }
                if ( !UpdateProcThreadAttribute(
                         list(), 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &handle_, sizeof( handle_ ), nullptr, nullptr ) )
                {
                    const DWORD code = GetLastError();
                    DeleteProcThreadAttributeList( list() );
                    throw windows_failure( "the output handle cannot be given to a new process", code );
                }
            }

            ~InheritedHandleList()
            {
                DeleteProcThreadAttributeList( list() );
            }

            InheritedHandleList( const InheritedHandleList& ) = delete;
            InheritedHandleList& operator=( const InheritedHandleList& ) = delete;

            LPPROC_THREAD_ATTRIBUTE_LIST list()
            {
                return reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>( buffer_.data() );
            }

        private:
            HANDLE handle_;  // Kept here: the list points to it until it ends
            std::vector<unsigned char> buffer_;
        };

        // Opens the output file, or NUL when there is none, as a handle the
        // program inherits.
        //
        HANDLE open_output( const Command& command )
        {
            const std::filesystem::path file =
                command.output_file.empty() ? std::filesystem::path( L"NUL" ) : command.output_file;
            SECURITY_ATTRIBUTES inherited{ sizeof( SECURITY_ATTRIBUTES ), nullptr, TRUE };
            const HANDLE handle = CreateFileW(
                file.c_str(),
                command.append_output ? FILE_APPEND_DATA : GENERIC_WRITE,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                &inherited,
                command.append_output ? OPEN_ALWAYS : CREATE_ALWAYS,
                FILE_ATTRIBUTE_NORMAL,
                nullptr );
            if ( handle == INVALID_HANDLE_VALUE )
            {
                const DWORD code = GetLastError();
                throw windows_failure( "the output file " + path_to_utf8( file ) + " cannot be opened", code );
            }

            return handle;
        }
    }  // namespace

    ChildProcess start_command( const Command& command, void* const windows_job )
    {
        check_command( command );

        OwnedHandle output( open_output( command ) );
        InheritedHandleList handles( output.get() );
        STARTUPINFOEXW startup{};
        startup.StartupInfo.cb = sizeof( startup );
        startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        startup.StartupInfo.hStdOutput = output.get();
        startup.StartupInfo.hStdError = output.get();
        startup.lpAttributeList = handles.list();

        // A program given with its folder is started from that path alone;
        // a name alone is looked up by Windows, in PATH among others. The
        // process starts suspended, so it is in the job object before it
        // runs any code.
        const std::filesystem::path program = path_from_utf8( command.program );
        std::wstring command_line = text::utf8_to_utf16( windows_command_line( command.program, command.arguments ) );
        std::wstring environment = environment_block( command.environment );
        const std::wstring folder = command.folder.wstring();
        PROCESS_INFORMATION created{};
        if ( !CreateProcessW(
                 program.has_parent_path() ? program.c_str() : nullptr,
                 command_line.data(),
                 nullptr,
                 nullptr,
                 TRUE,
                 CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED | CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT,
                 environment.data(),
                 folder.empty() ? nullptr : folder.c_str(),
                 &startup.StartupInfo,
                 &created ) )
        {
            const DWORD code = GetLastError();
            throw windows_failure( "the program " + command.program + " cannot be started", code );
        }

        OwnedHandle process( created.hProcess );
        const OwnedHandle thread( created.hThread );
        if ( windows_job != nullptr && !AssignProcessToJobObject( windows_job, process.get() ) )
        {
            const CommandError failure = windows_failure(
                "the process of " + command.program + " cannot be put in the job object", GetLastError() );
            TerminateProcess( process.get(), 1 );
            throw failure;
        }

        if ( ResumeThread( thread.get() ) == static_cast<DWORD>( -1 ) )
        {
            const CommandError failure =
                windows_failure( "the process of " + command.program + " cannot be resumed", GetLastError() );
            TerminateProcess( process.get(), 1 );
            throw failure;
        }

        ChildProcess child;
        child.handle_ = process.release();
        child.id_ = created.dwProcessId;

        return child;
    }

    ChildProcess::~ChildProcess()
    {
        if ( handle_ != nullptr )
        {
            CloseHandle( handle_ );
        }
    }

    std::optional<int> ChildProcess::wait_for( const std::chrono::milliseconds time )
    {
        if ( handle_ == nullptr )
        {
            throw CommandError( "there is no program to wait for" );
        }

        const DWORD result = WaitForSingleObject( handle_, static_cast<DWORD>( time.count() ) );
        if ( result == WAIT_TIMEOUT )
        {
            return std::nullopt;
        }

        DWORD code = 0;
        if ( result != WAIT_OBJECT_0 || !GetExitCodeProcess( handle_, &code ) )
        {
            throw windows_failure( "the end of process " + std::to_string( id_ ) + " cannot be seen", GetLastError() );
        }

        return static_cast<int>( code );
    }

    void ChildProcess::terminate()
    {
        // A process that has ended already cannot be ended again; that is
        // no failure, so the result is not checked.
        if ( handle_ != nullptr )
        {
            TerminateProcess( handle_, 1 );
        }
    }

    EnvironmentVariables environment_of_service()
    {
        EnvironmentVariables variables;
        wchar_t* const block = GetEnvironmentStringsW();
        if ( block == nullptr )
        {
            return variables;
        }

        for ( const wchar_t* entry = block; *entry != L'\0'; entry += std::wcslen( entry ) + 1 )
        {
            try
            {
                const std::optional<std::pair<std::string, std::string>> variable =
                    split_variable( text::utf16_to_utf8( entry ) );
                if ( variable )
                {
                    variables.push_back( *variable );
                }
            }
            catch ( const std::range_error& )
            {
                // Not valid UTF-16: left out, as the comment of the
                // function says.
            }
        }
        FreeEnvironmentStringsW( block );

        return variables;
    }
#else
    namespace
    {
        // The error of a failed call of the system, with its message.
        //
        CommandError system_failure( const std::string& action, const int code )
        {
            return CommandError( action + ": " + std::strerror( code ) + " (errno " + std::to_string( code ) + ")" );
        }

        // The actions posix_spawnp takes in the new process before it runs
        // the program, freed when the object ends.
        //
        class FileActions
        {
        public:
            FileActions()
            {
                posix_spawn_file_actions_init( &actions_ );
            }

            ~FileActions()
            {
                posix_spawn_file_actions_destroy( &actions_ );
            }

            FileActions( const FileActions& ) = delete;
            FileActions& operator=( const FileActions& ) = delete;

            posix_spawn_file_actions_t* get()
            {
                return &actions_;
            }

        private:
            posix_spawn_file_actions_t actions_;
        };
    }  // namespace

    ChildProcess start_command( const Command& command, void* )
    {
        check_command( command );

        // A folder of its own needs a newer C library than the project
        // needs, so the program starts in the folder of the service.
        if ( !command.folder.empty() )
        {
            throw CommandError( "a folder of its own for " + command.program + " is not supported on this system" );
        }

        // The standard input is empty; the output and the errors go to the
        // output file, made readable by the user of the service alone.
        FileActions actions;
        const std::string output =
            command.output_file.empty() ? std::string( "/dev/null" ) : path_to_utf8( command.output_file );
        const int output_flags = O_WRONLY | O_CREAT | ( command.append_output ? O_APPEND : O_TRUNC );
        posix_spawn_file_actions_addopen( actions.get(), STDIN_FILENO, "/dev/null", O_RDONLY, 0 );
        posix_spawn_file_actions_addopen( actions.get(), STDOUT_FILENO, output.c_str(), output_flags, 0600 );
        posix_spawn_file_actions_adddup2( actions.get(), STDOUT_FILENO, STDERR_FILENO );

        std::vector<std::string> arguments = { command.program };
        arguments.insert( arguments.end(), command.arguments.begin(), command.arguments.end() );
        std::vector<char*> argv;
        for ( std::string& argument : arguments )
        {
            argv.push_back( argument.data() );
        }
        argv.push_back( nullptr );

        std::vector<std::string> entries;
        for ( const auto& [name, value] : command.environment )
        {
            entries.push_back( name + "=" + value );
        }
        std::vector<char*> envp;
        for ( std::string& entry : entries )
        {
            envp.push_back( entry.data() );
        }
        envp.push_back( nullptr );

        pid_t pid = 0;
        const int result =
            posix_spawnp( &pid, command.program.c_str(), actions.get(), nullptr, argv.data(), envp.data() );
        if ( result != 0 )
        {
            throw system_failure( "the program " + command.program + " cannot be started", result );
        }

        ChildProcess child;
        child.id_ = static_cast<unsigned long>( pid );

        return child;
    }

    ChildProcess::~ChildProcess() = default;

    std::optional<int> ChildProcess::wait_for( const std::chrono::milliseconds time )
    {
        if ( exit_code_ )
        {
            return exit_code_;
        }

        if ( id_ == 0 )
        {
            throw CommandError( "there is no program to wait for" );
        }

        const auto end = std::chrono::steady_clock::now() + time;
        while ( true )
        {
            int status = 0;
            const pid_t result = waitpid( static_cast<pid_t>( id_ ), &status, WNOHANG );
            if ( result == -1 && errno != EINTR )
            {
                throw system_failure( "the end of process " + std::to_string( id_ ) + " cannot be seen", errno );
            }

            if ( result > 0 )
            {
                exit_code_ = WIFEXITED( status ) ? WEXITSTATUS( status ) : 128 + WTERMSIG( status );
                return exit_code_;
            }

            if ( std::chrono::steady_clock::now() >= end )
            {
                return std::nullopt;
            }
            std::this_thread::sleep_for( wait_step );
        }
    }

    void ChildProcess::terminate()
    {
        // A program that has ended and been collected has no process id
        // any more, which another program may have taken.
        if ( id_ != 0 && !exit_code_ )
        {
            kill( static_cast<pid_t>( id_ ), SIGKILL );
        }
    }

    EnvironmentVariables environment_of_service()
    {
        EnvironmentVariables variables;
        for ( char** entry = environ; *entry != nullptr; ++entry )
        {
            const std::optional<std::pair<std::string, std::string>> variable = split_variable( *entry );
            if ( variable )
            {
                variables.push_back( *variable );
            }
        }

        return variables;
    }
#endif
}  // namespace ev_charging::infrastructure
