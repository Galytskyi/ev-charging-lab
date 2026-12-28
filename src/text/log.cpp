// Writes the log of the service: each event becomes one line of UTF-8 text
// on the standard output, built by format_log_line and written whole, under
// a lock, by write_log.
//

#include "text/log.h"

#include <cstddef>
#include <cstdio>
#include <ctime>
#include <mutex>

namespace ev_charging::text
{
    namespace
    {
        // The time of an event as text, "2026-12-20T10:20:30Z": the date
        // and the time in UTC to the second, as ISO 8601 writes them.
        //
        constexpr const char* time_format = "%Y-%m-%dT%H:%M:%SZ";

        // The room for that text: its 20 characters and the null at the end.
        //
        constexpr std::size_t time_text_capacity = 21;

        // The name of a level as it stands in the line.
        //
        const char* level_name( const LogLevel level )
        {
            switch ( level )
            {
                case LogLevel::info:
                    return "INFO";
                case LogLevel::error:
                    return "ERROR";
            }

            return "UNKNOWN";
        }

        // Writes a point in time as text in UTC. gmtime_s of Windows and
        // gmtime_r of Linux are the forms of gmtime that do not share one
        // result between threads; their arguments come in a different order.
        //
        std::string format_time( const std::chrono::system_clock::time_point time )
        {
            const std::time_t seconds = std::chrono::system_clock::to_time_t( time );
            std::tm parts{};
#ifdef _WIN32
            gmtime_s( &parts, &seconds );
#else
            gmtime_r( &seconds, &parts );
#endif
            char text[time_text_capacity] = {};
            const std::size_t length = std::strftime( text, sizeof( text ), time_format, &parts );

            return std::string( text, length );
        }

        // Keeps whole lines apart when several threads write at once.
        //
        std::mutex output_lock;
    }  // namespace

    std::string format_log_line(
        const std::chrono::system_clock::time_point time,
        const LogLevel level,
        const std::string_view message )
    {
        std::string line = format_time( time );
        line += ' ';
        line += level_name( level );
        line += ' ';

        // A line break in the message would start a new line that is not
        // an event. The bytes of a line break never occur inside another
        // character in UTF-8, so they are replaced one by one.
        for ( const char character : message )
        {
            line += ( character == '\n' || character == '\r' ) ? ' ' : character;
        }

        line += '\n';

        return line;
    }

    void write_log( const LogLevel level, const std::string_view message )
    {
        const std::string line = format_log_line( std::chrono::system_clock::now(), level, message );

        // The line goes out in one write, so the console gets every
        // character whole, and is flushed at once.
        const std::lock_guard<std::mutex> lock( output_lock );
        std::fwrite( line.data(), 1, line.size(), stdout );
        std::fflush( stdout );
    }
}  // namespace ev_charging::text
