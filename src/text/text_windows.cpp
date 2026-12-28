// Converts text between UTF-8 and UTF-16 with the two conversion functions
// of Windows. Each conversion runs twice: the first call measures the
// result, the second writes it into a string of that size.
//
// The flags MB_ERR_INVALID_CHARS and WC_ERR_INVALID_CHARS make Windows fail
// on text that is not valid, instead of putting a replacement character in
// its place; the failure becomes std::range_error.
//
// On Linux this file compiles to nothing: text is UTF-8 there already.
//

#ifdef _WIN32

#include "text/text_windows.h"

#include <cstddef>
#include <limits>
#include <stdexcept>
#include <windows.h>

namespace ev_charging::text
{
    namespace
    {
        // The Windows functions take the length of the text as an int.
        // Longer text cannot be passed in one call; the service never has
        // such text, so it is refused rather than converted in parts.
        //
        int length_for_windows( const std::size_t length )
        {
            if ( length > static_cast<std::size_t>( std::numeric_limits<int>::max() ) )
            {
                throw std::range_error( "the text is too long to convert" );
            }

            return static_cast<int>( length );
        }
    }  // namespace

    std::wstring utf8_to_utf16( const std::string_view text )
    {
        // Windows refuses a conversion of zero characters, so empty text
        // is answered here.
        if ( text.empty() )
        {
            return std::wstring();
        }

        const int length = length_for_windows( text.size() );
        const int size = MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), length, nullptr, 0 );
        if ( size <= 0 )
        {
            throw std::range_error( "the text is not valid UTF-8" );
        }

        std::wstring result( static_cast<std::size_t>( size ), L'\0' );
        MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), length, result.data(), size );

        return result;
    }

    std::string utf16_to_utf8( const std::wstring_view text )
    {
        if ( text.empty() )
        {
            return std::string();
        }

        // The last two arguments must be null with CP_UTF8: there is no
        // default character, every character has a form in UTF-8.
        const int length = length_for_windows( text.size() );
        const int size =
            WideCharToMultiByte( CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), length, nullptr, 0, nullptr, nullptr );
        if ( size <= 0 )
        {
            throw std::range_error( "the text is not valid UTF-16" );
        }

        std::string result( static_cast<std::size_t>( size ), '\0' );
        WideCharToMultiByte(
            CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), length, result.data(), size, nullptr, nullptr );

        return result;
    }

    std::vector<std::string> arguments_to_utf8( const int argc, const wchar_t* const* const argv )
    {
        std::vector<std::string> arguments;
        for ( int index = 0; index < argc; ++index )
        {
            arguments.push_back( utf16_to_utf8( argv[index] ) );
        }

        return arguments;
    }
}  // namespace ev_charging::text

#endif
