// Turns paths into UTF-8 text and back, and finds the folder of the
// program.
//
// std::filesystem::u8path reads UTF-8 text and path.u8string() writes it,
// on every system. Both are replaced in C++20 (by char8_t text), which is
// why no other file calls them.
//

#include "infrastructure/paths.h"

#include <string>
#include <system_error>

#ifdef _WIN32
#include <algorithm>
#include <cstddef>
#include <windows.h>
#endif

namespace ev_charging::infrastructure
{
    std::filesystem::path path_from_utf8( const std::string_view text )
    {
        return std::filesystem::u8path( text.begin(), text.end() );
    }

    std::string path_to_utf8( const std::filesystem::path& path )
    {
        return path.u8string();
    }

#ifdef _WIN32
    namespace
    {
        // The room for the path of the program at the first try: the classic
        // limit of a Windows path, enough on most machines.
        //
        constexpr std::size_t first_path_capacity = MAX_PATH;

        // The longest path Windows supports, in UTF-16 units. The room grows
        // up to it when the path is longer than the classic limit.
        //
        constexpr std::size_t longest_path_capacity = 32767;
    }  // namespace

    std::filesystem::path program_folder()
    {
        // GetModuleFileNameW gives the path in UTF-16, which a path keeps as
        // it is. When the room is too small, it fills the room up and
        // returns its size; then the room grows and the call is repeated.
        std::wstring buffer( first_path_capacity, L'\0' );
        while ( true )
        {
            const DWORD length = GetModuleFileNameW( nullptr, buffer.data(), static_cast<DWORD>( buffer.size() ) );
            if ( length == 0 )
            {
                throw std::system_error(
                    static_cast<int>( GetLastError() ), std::system_category(), "the path of the program is unknown" );
            }

            if ( length < buffer.size() )
            {
                buffer.resize( length );

                return std::filesystem::path( buffer ).parent_path();
            }

            if ( buffer.size() >= longest_path_capacity )
            {
                throw std::system_error(
                    ERROR_INSUFFICIENT_BUFFER, std::system_category(), "the path of the program is too long" );
            }

            buffer.resize( std::min( buffer.size() * 2, longest_path_capacity ) );
        }
    }
#else
    std::filesystem::path program_folder()
    {
        // Linux shows the program file of every process as the link
        // /proc/self/exe; read_symlink throws std::filesystem::filesystem_error,
        // a std::system_error, when it cannot read it.
        return std::filesystem::read_symlink( "/proc/self/exe" ).parent_path();
    }
#endif
}  // namespace ev_charging::infrastructure
