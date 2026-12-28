// Tests that the service reports the version written in project() of the
// root CMakeLists.txt. The build gives that number to this test as
// EVC_EXPECTED_VERSION, apart from the definition the code itself is built
// with, so a version that is lost or changed on its way into the code fails
// here.
//

#include "composition/version_text.h"
#include "domain/version.h"

#include <gtest/gtest.h>
#include <string>

namespace
{
    // The version the code reports is the version of the project.
    //
    TEST( ProductVersion, EqualsTheVersionOfTheProject )
    {
        EXPECT_EQ( ev_charging::domain::product_version(), EVC_EXPECTED_VERSION );
    }

    // --version prints the name of the program, a space and the version of
    // the project.
    //
    TEST( VersionText, NamesTheProgramAndTheVersionOfTheProject )
    {
        const std::string expected = std::string( "ev-charging-service " ) + EVC_EXPECTED_VERSION;

        EXPECT_EQ( ev_charging::composition::version_text(), expected );
    }
}  // namespace
