// Tests that paths keep every letter on their way between UTF-8 text and
// the file system: a folder and a file named with Ukrainian, Russian and
// French letters and an emoji are made, found and read back under the same
// name, and the folder of the program is found.
//

#include "infrastructure/paths.h"

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <iterator>
#include <string>
#include <system_error>
#include <vector>

namespace
{
    // A name with letters of several languages and an emoji, in UTF-8.
    //
    const std::string sample_name = "Київ Подъезд Crème 🔌";

    // The folder the tests make their files in, inside the temporary folder
    // of the system. It is removed before and after each test that uses it.
    //
    class PathsOnDisk : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            root_ = std::filesystem::temp_directory_path() / "evc-paths-test";
            remove_root();
        }

        void TearDown() override
        {
            remove_root();
        }

        // Removes the folder of the tests with everything in it. A folder
        // that is not there is no error.
        //
        void remove_root() const
        {
            std::error_code error;
            std::filesystem::remove_all( root_, error );
        }

        std::filesystem::path root_;
    };

    // UTF-8 text made into a path and back is the text it was.
    //
    TEST( PathText, GivesBackTheSameTextAfterTheRoundTrip )
    {
        using namespace ev_charging::infrastructure;

        const std::string text = "stations/" + sample_name + "/profile.json";

        EXPECT_EQ( path_to_utf8( path_from_utf8( text ) ), text );
    }

    // The parts of a path made from UTF-8 keep their letters.
    //
    TEST( PathText, KeepsTheLettersOfEachPart )
    {
        using namespace ev_charging::infrastructure;

        const std::filesystem::path path = path_from_utf8( "stations/" + sample_name );

        EXPECT_EQ( path_to_utf8( path.filename() ), sample_name );
        EXPECT_EQ( path_to_utf8( path.parent_path() ), "stations" );
    }

#ifdef _WIN32
    // On Windows a path keeps its text in UTF-16; a path made from UTF-8
    // holds the same characters there.
    //
    TEST( PathText, HoldsTheSameCharactersInTheFormOfWindows )
    {
        const std::filesystem::path path = ev_charging::infrastructure::path_from_utf8( sample_name );

        EXPECT_EQ( path.native(), std::wstring( L"Київ Подъезд Crème 🔌" ) );
    }
#endif

    // A folder and a file named in several languages are made on disk,
    // found, read and listed back under the same names.
    //
    TEST_F( PathsOnDisk, MakesAndFindsAFolderAndAFileNamedInAnyLanguage )
    {
        using namespace ev_charging::infrastructure;

        const std::filesystem::path folder = root_ / path_from_utf8( sample_name );
        const std::filesystem::path file = folder / path_from_utf8( "Подъезд.txt" );
        ASSERT_TRUE( std::filesystem::create_directories( folder ) );
        {
            std::ofstream output( file, std::ios::binary );
            output << sample_name;
        }

        ASSERT_TRUE( std::filesystem::is_regular_file( file ) );

        std::ifstream input( file, std::ios::binary );
        const std::string content( ( std::istreambuf_iterator<char>( input ) ), std::istreambuf_iterator<char>() );
        EXPECT_EQ( content, sample_name );

        std::vector<std::string> names;
        for ( const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator( root_ ) )
        {
            names.push_back( path_to_utf8( entry.path().filename() ) );
        }

        EXPECT_EQ( names, std::vector<std::string>{ sample_name } );
    }

    // The folder of the program is a folder that exists: the folder of this
    // test program.
    //
    TEST( ProgramFolder, IsAFolderThatExists )
    {
        const std::filesystem::path folder = ev_charging::infrastructure::program_folder();

        EXPECT_TRUE( folder.is_absolute() );
        EXPECT_TRUE( std::filesystem::is_directory( folder ) );
    }
}  // namespace
