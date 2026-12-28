#pragma once

// The one place where text changes between UTF-8 and UTF-16.
//
// Inside the service text is UTF-8 in std::string. Windows gives and takes
// text as UTF-16 (wchar_t): the command line, environment variables, paths,
// starting a process. Every such boundary converts here, so no other file
// calls MultiByteToWideChar or WideCharToMultiByte, and no other file uses
// the narrow Windows functions, which work in the local code page and lose
// letters.
//
// Linux gives and takes UTF-8 bytes as they are, so these functions exist
// only on Windows; the code of Linux passes the text through unchanged.
//

#ifdef _WIN32

#include <string>
#include <string_view>
#include <vector>

namespace ev_charging::text
{
    // Converts UTF-8 text to UTF-16 for a Windows call. Every character
    // keeps its value; a character outside the Basic Multilingual Plane,
    // such as an emoji, becomes a surrogate pair.
    //
    // Throws std::range_error when the text is not valid UTF-8: bad bytes
    // are refused, never replaced with a question mark.
    //
    std::wstring utf8_to_utf16( std::string_view text );

    // Converts UTF-16 text from Windows to UTF-8 for the service.
    //
    // Throws std::range_error when the text is not valid UTF-16, for example
    // half of a surrogate pair: such text cannot be written in UTF-8.
    //
    std::string utf16_to_utf8( std::wstring_view text );

    // Converts the command line that wmain receives to UTF-8, one string
    // for each argument; the first one is the program itself. argc counts
    // the arguments in argv.
    //
    // Throws std::range_error when an argument is not valid UTF-16.
    //
    std::vector<std::string> arguments_to_utf8( int argc, const wchar_t* const* argv );
}  // namespace ev_charging::text

#endif
