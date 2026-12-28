// Tests that a file of a folder is read by its relative path, that no
// relative path reads a file outside the folder, and that the files of one
// kind of a folder are read all at once. The folder of the tests
// has letters of several languages and an emoji in its name, and a file
// lies next to it, outside, to be reached for.
//

#include "infrastructure/folder_files.h"
#include "infrastructure/paths.h"

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

namespace
{
    using ev_charging::infrastructure::path_from_utf8;
    using ev_charging::infrastructure::read_file_in_folder;

    // The text of the file outside the folder, which no read may give.
    //
    const std::string outside_text = "outside the folder";

    // A folder "Київ Подъезд Crème 🔌/ui" in the temporary folder of the
    // system with the files index.html and "мапа/карта.json", and the file
    // secret.txt next to ui, outside it. It is removed before and after
    // each test.
    //
    class FolderFiles : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            root_ = std::filesystem::temp_directory_path() / "evc-folder-files-test" /
                    path_from_utf8( "Київ Подъезд Crème 🔌" );
            remove_root();

            folder_ = root_ / "ui";
            std::filesystem::create_directories( folder_ / path_from_utf8( "мапа" ) );
            write_file( folder_ / "index.html", "<p>page</p>" );
            write_file( folder_ / path_from_utf8( "мапа/карта.json" ), "{}" );
            write_file( root_ / "secret.txt", outside_text );
            write_file( root_ / "ui-old.txt", outside_text );
        }

        void TearDown() override
        {
            remove_root();
        }

        // Writes the text to a new file.
        //
        static void write_file( const std::filesystem::path& path, const std::string& text )
        {
            std::ofstream stream( path, std::ios::binary );
            stream << text;
        }

        // Removes the folder of the tests with everything in it. A folder
        // that is not there is no error.
        //
        void remove_root() const
        {
            std::error_code error;
            std::filesystem::remove_all( root_.parent_path(), error );
        }

        std::filesystem::path root_;
        std::filesystem::path folder_;
    };

    // A file of the folder, and a file in a folder inside it, are read with
    // their bytes; the names may have letters of any language.
    //
    TEST_F( FolderFiles, ReadsAFileOfTheFolder )
    {
        EXPECT_EQ( read_file_in_folder( folder_, "index.html" ), std::optional<std::string>( "<p>page</p>" ) );
        EXPECT_EQ( read_file_in_folder( folder_, "мапа/карта.json" ), std::optional<std::string>( "{}" ) );
    }

    // A file that is not there, and a folder, give nothing.
    //
    TEST_F( FolderFiles, GivesNothingForAMissingFileOrAFolder )
    {
        EXPECT_FALSE( read_file_in_folder( folder_, "missing.js" ).has_value() );
        EXPECT_FALSE( read_file_in_folder( folder_, "мапа" ).has_value() );
        EXPECT_FALSE( read_file_in_folder( folder_, "" ).has_value() );
    }

    // No relative path reads a file outside the folder: not through "..",
    // not as an absolute path, and not through a name that only starts like
    // the folder.
    //
    TEST_F( FolderFiles, NeverReadsAFileOutsideTheFolder )
    {
        const std::string secret = ev_charging::infrastructure::path_to_utf8( root_ / "secret.txt" );
        const std::vector<std::string> outside = {
            "../secret.txt",
            "мапа/../../secret.txt",
            "./../secret.txt",
            "../ui-old.txt",
            secret,
        };

        for ( const std::string& path : outside )
        {
            EXPECT_FALSE( read_file_in_folder( folder_, path ).has_value() ) << "the path \"" << path << "\" is read";
        }
    }

    // A folder that does not exist, or an empty path of a folder, holds no
    // files: the files of the current folder are not read instead.
    //
    TEST_F( FolderFiles, GivesNothingWithoutTheFolder )
    {
        EXPECT_FALSE( read_file_in_folder( root_ / "missing", "index.html" ).has_value() );
        EXPECT_FALSE( read_file_in_folder( std::filesystem::path(), "CMakeLists.txt" ).has_value() );
    }

    // The files of one kind of the folder come with their bytes, sorted by
    // path; the files of another kind and those of a folder inside it are
    // left out. A folder that does not exist gives nothing.
    //
    TEST_F( FolderFiles, ReadsTheFilesOfOneKindOfTheFolder )
    {
        write_file( folder_ / path_from_utf8( "b-станція.json" ), "{\"b\":1}" );
        write_file( folder_ / "a.json", "{\"a\":1}" );

        const std::optional<std::vector<ev_charging::infrastructure::FolderFile>> files =
            ev_charging::infrastructure::read_files_of_folder( folder_, ".json" );
        ASSERT_TRUE( files.has_value() );
        ASSERT_EQ( files->size(), 2U );
        EXPECT_EQ( ( *files )[0].path, folder_ / "a.json" );
        EXPECT_EQ( ( *files )[0].content, "{\"a\":1}" );
        EXPECT_EQ( ( *files )[1].path, folder_ / path_from_utf8( "b-станція.json" ) );
        EXPECT_EQ( ( *files )[1].content, "{\"b\":1}" );

        EXPECT_FALSE( ev_charging::infrastructure::read_files_of_folder( root_ / "missing", ".json" ).has_value() );
    }
}  // namespace
