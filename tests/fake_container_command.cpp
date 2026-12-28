// A stand-in for podman or docker in the tests of the container runtime.
// It starts no container: it writes down how it was called, so a test can
// read the exact arguments and environment the runtime gave the command.
//
//   fake-container-command <record file> <arguments of the command...>
//
// Each call adds to the record file:
//
//   call
//   argument run
//   argument -d
//   ...
//   variable PATH                      every variable, by name
//   variable EVC_STATION_ID=st-7f3a    with the value for the EVC_ ones
//
// It answers as a container command does where it matters to the runtime:
//
//   network inspect ...   exit 1 until a "network create" was called,
//                         which leaves <record file>.network behind
//   run ... missing-image exit 125, as for an image that is not there
//   anything else         exit 0
//
// A line break in a value is written as "\n", so each line holds one item.
//

#include "infrastructure/command.h"
#include "infrastructure/paths.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include "text/text_windows.h"
#endif

namespace
{
    using ev_charging::infrastructure::path_from_utf8;

    // The image name the tests use for an image that is not there.
    //
    const std::string missing_image = "missing-image";

    // The value with each line break written as "\n".
    //
    std::string one_line( const std::string& value )
    {
        std::string line;
        for ( const char character : value )
        {
            if ( character == '\n' )
            {
                line += "\\n";
            }
            else if ( character != '\r' )
            {
                line += character;
            }
        }

        return line;
    }

    // Writes the call down and gives the exit code of the command.
    //
    int fake_command( const std::vector<std::string>& arguments )
    {
        if ( arguments.empty() )
        {
            return 2;
        }

        const std::filesystem::path record = path_from_utf8( arguments.front() );
        const std::vector<std::string> command( arguments.begin() + 1, arguments.end() );

        std::ofstream file( record, std::ios::binary | std::ios::app );
        file << "call\n";
        for ( const std::string& argument : command )
        {
            file << "argument " << one_line( argument ) << '\n';
        }
        for ( const auto& [name, value] : ev_charging::infrastructure::environment_of_service() )
        {
            file << "variable " << name;
            if ( name.rfind( "EVC_", 0 ) == 0 )
            {
                file << '=' << one_line( value );
            }
            file << '\n';
        }
        file.close();

        std::filesystem::path network_mark = record;
        network_mark += ".network";
        const bool network_call = command.size() >= 2 && command[0] == "network";
        if ( network_call && command[1] == "create" )
        {
            std::ofstream( network_mark, std::ios::binary ) << "made\n";
            return 0;
        }

        if ( network_call && command[1] == "inspect" )
        {
            return std::filesystem::exists( network_mark ) ? 0 : 1;
        }

        if ( !command.empty() && command[0] == "run" && command.back() == missing_image )
        {
            return 125;
        }

        return 0;
    }
}  // namespace

#ifdef _WIN32
int wmain( const int argc, wchar_t* argv[] )
{
    const std::vector<std::string> arguments = ev_charging::text::arguments_to_utf8( argc, argv );
    return fake_command( std::vector<std::string>( arguments.begin() + 1, arguments.end() ) );
}
#else
int main( const int argc, char* argv[] )
{
    return fake_command( std::vector<std::string>( argv + 1, argv + argc ) );
}
#endif
