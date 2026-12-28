// Tests that environment variables are read as UTF-8 text: a value and a
// name with Ukrainian, Russian and French letters and an emoji come back
// unchanged, and a variable that is not set gives nothing.
//
// The tests set the variables with the system's own calls, the wide ones on
// Windows, so the value reaches the service the way it does from a shell,
// and remove them at the end.
//

#include "text/environment.h"

#include <cstdlib>
#include <gtest/gtest.h>
#include <optional>
#include <string>

namespace
{
    // The value of the variables in UTF-8, as the service must see it.
    //
    const std::string sample_utf8 = "Київ Подъезд Crème 🔌";

#ifdef _WIN32
    // The same value in UTF-16, as Windows keeps it.
    //
    const std::wstring sample_utf16 = L"Київ Подъезд Crème 🔌";

    // Sets an environment variable of this process. An empty value removes
    // the variable.
    //
    void set_variable( const std::wstring& name, const std::wstring& value )
    {
        ASSERT_EQ( _wputenv_s( name.c_str(), value.c_str() ), 0 );
    }

    // Removes an environment variable of this process.
    //
    void remove_variable( const std::wstring& name )
    {
        set_variable( name, L"" );
    }

    // The names of the test variables and the value they get, in the form
    // the system takes them.
    //
    const std::wstring ascii_name = L"EVC_TEST_TEXT";
    const std::wstring letters_name = L"EVC_TEST_Київ";
    const std::wstring sample_value = sample_utf16;
#else
    // Sets an environment variable of this process; Linux keeps the UTF-8
    // bytes as they are.
    //
    void set_variable( const std::string& name, const std::string& value )
    {
        ASSERT_EQ( setenv( name.c_str(), value.c_str(), 1 ), 0 );
    }

    // Removes an environment variable of this process.
    //
    void remove_variable( const std::string& name )
    {
        ASSERT_EQ( unsetenv( name.c_str() ), 0 );
    }

    // The names of the test variables and the value they get, in the form
    // the system takes them.
    //
    const std::string ascii_name = "EVC_TEST_TEXT";
    const std::string letters_name = "EVC_TEST_Київ";
    const std::string sample_value = sample_utf8;
#endif

    // A value with letters of several languages and an emoji comes back as
    // the same UTF-8 text.
    //
    TEST( EnvironmentVariable, ReadsAValueWithLettersOfAnyLanguage )
    {
        set_variable( ascii_name, sample_value );

        const std::optional<std::string> value = ev_charging::text::environment_variable( "EVC_TEST_TEXT" );
        remove_variable( ascii_name );

        ASSERT_TRUE( value.has_value() );
        EXPECT_EQ( *value, sample_utf8 );
    }

    // A name that holds letters outside ASCII finds its variable too.
    //
    TEST( EnvironmentVariable, FindsAVariableWhoseNameHoldsLettersOutsideAscii )
    {
        set_variable( letters_name, sample_value );

        const std::optional<std::string> value = ev_charging::text::environment_variable( "EVC_TEST_Київ" );
        remove_variable( letters_name );

        ASSERT_TRUE( value.has_value() );
        EXPECT_EQ( *value, sample_utf8 );
    }

    // A variable that is not set gives nothing.
    //
    TEST( EnvironmentVariable, GivesNothingForAVariableThatIsNotSet )
    {
        remove_variable( ascii_name );

        EXPECT_FALSE( ev_charging::text::environment_variable( "EVC_TEST_TEXT" ).has_value() );
    }
}  // namespace
