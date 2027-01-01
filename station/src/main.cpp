// The entry point of ev-charging-station, the program of one simulated charging
// station. It only turns the command line into UTF-8 and hands it to
// run_program, which returns the exit code.
//
// On Windows the command line comes as UTF-16 through wmain, because the
// narrow main receives it in the local code page and loses letters. The
// console is switched to UTF-8 for as long as the program runs, so it shows
// every letter of the output. On Linux the command line and the terminal
// are UTF-8 already.
//

#include "program.h"
#include "text/console.h"
#include "text/log.h"
#include "text/text_windows.h"

#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
int wmain( const int argc, wchar_t* argv[] )
{
    const ev_charging::text::Utf8Console console;

    // An argument that is not valid UTF-16 cannot become UTF-8 text; it is
    // refused like any other wrong argument.
    std::vector<std::string> arguments;
    try
    {
        arguments = ev_charging::text::arguments_to_utf8( argc, argv );
    }
    catch ( const std::range_error& )
    {
        ev_charging::text::write_log( ev_charging::text::LogLevel::error, "an argument is not valid text" );
        return ev_charging::station::exit_settings_error;
    }

    return ev_charging::station::run_program( arguments );
}
#else
int main( const int argc, char* argv[] )
{
    const ev_charging::text::Utf8Console console;

    return ev_charging::station::run_program( std::vector<std::string>( argv, argv + argc ) );
}
#endif
