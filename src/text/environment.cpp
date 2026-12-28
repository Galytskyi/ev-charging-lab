// Reads environment variables as UTF-8 text.
//
// On Windows the name goes to the C runtime as UTF-16 and the value comes
// back as UTF-16, converted in text_windows. The call is _wdupenv_s, the
// form of _wgetenv that copies the value: _wgetenv gives a pointer into the
// environment of the process, which another thread may change, and Visual
// Studio stops the build on it as unsafe. On Linux the value is UTF-8 bytes
// already and is read with std::getenv.
//

#include "text/environment.h"

#include "text/text_windows.h"

#include <cstdlib>
#include <memory>
#include <string>

namespace ev_charging::text
{
#ifdef _WIN32
    std::optional<std::string> environment_variable( const std::string_view name )
    {
        const std::wstring wide_name = utf8_to_utf16( name );

        wchar_t* raw_value = nullptr;
        std::size_t length = 0;
        if ( _wdupenv_s( &raw_value, &length, wide_name.c_str() ) != 0 )
        {
            return std::nullopt;
        }

        // The C runtime allocated the copy with malloc, so free releases it
        // on every way out of this function.
        const std::unique_ptr<wchar_t, decltype( &std::free )> value( raw_value, &std::free );
        if ( !value )
        {
            return std::nullopt;
        }

        return utf16_to_utf8( value.get() );
    }
#else
    std::optional<std::string> environment_variable( const std::string_view name )
    {
        const std::string name_text( name );
        const char* const value = std::getenv( name_text.c_str() );
        if ( value == nullptr )
        {
            return std::nullopt;
        }

        return std::string( value );
    }
#endif
}  // namespace ev_charging::text
