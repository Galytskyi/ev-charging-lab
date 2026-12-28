// Tests that the translation files of the page give the available
// languages: a file named by an ISO 639-1 code with "schema_version": 1
// gives its language, and a file of another version, one that is not
// UTF-8 or not JSON, and one with another name are skipped with a line
// that names the file and the reason. The folder of the tests has letters
// of several languages and an emoji in its path.
//

#include "domain/languages.h"
#include "infrastructure/locales.h"
#include "infrastructure/paths.h"

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <string>
#include <system_error>
#include <vector>

namespace
{
    using ev_charging::domain::is_language_code;
    using ev_charging::infrastructure::locale_file_problem;
    using ev_charging::infrastructure::LocaleFile;
    using ev_charging::infrastructure::Locales;
    using ev_charging::infrastructure::path_from_utf8;
    using ev_charging::infrastructure::path_to_utf8;
    using ev_charging::infrastructure::read_locales;

    // A good translation file, with a text in Ukrainian.
    //
    const std::string good_content = R"({ "schema_version": 1, "texts": { "app.name": "Зарядні станції" } })";

    // The problem of a file locales/<file_name> with the content.
    //
    std::string problem_of( const std::string& content, const std::string& file_name = "uk.json" )
    {
        return locale_file_problem( LocaleFile{ path_from_utf8( "locales/" + file_name ), content } );
    }

    // The codes of ISO 639-1 are known as they are written, and nothing
    // else is a code.
    //
    TEST( Locales, KnowsTheCodesOfIso6391 )
    {
        for ( const char* code : { "aa", "de", "en", "fr", "ru", "uk", "zu" } )
        {
            EXPECT_TRUE( is_language_code( code ) ) << code;
        }
        for ( const char* text : { "", "e", "EN", "Uk", "eng", "xx", "qq", "sh", "en-GB", "ук" } )
        {
            EXPECT_FALSE( is_language_code( text ) ) << text;
        }
    }

    // A good file has no problem, whatever other fields it holds.
    //
    TEST( Locales, TakesAGoodFile )
    {
        EXPECT_EQ( problem_of( good_content ), "" );
        EXPECT_EQ( problem_of( R"({"schema_version":1,"later_field":true})", "de.json" ), "" );
    }

    // A file of another version, or without a whole version, is skipped.
    //
    TEST( Locales, SkipsAFileOfAnotherVersion )
    {
        EXPECT_EQ( problem_of( R"({"schema_version":2,"texts":{}})" ), "schema_version is 2, not 1" );
        EXPECT_EQ( problem_of( R"({"schema_version":-1,"texts":{}})" ), "schema_version is -1, not 1" );
        EXPECT_EQ(
            problem_of( R"({"schema_version":"1","texts":{}})" ),
            "schema_version is not a whole number; this service reads 1" );
        EXPECT_EQ(
            problem_of( R"({"schema_version":1.5,"texts":{}})" ),
            "schema_version is not a whole number; this service reads 1" );
        EXPECT_EQ( problem_of( R"({"texts":{}})" ), "schema_version is missing; this service reads 1" );
    }

    // A file that is not UTF-8, not JSON or not one object is skipped.
    //
    TEST( Locales, SkipsAFileThatIsNotUtf8Json )
    {
        // "Київ" in the Windows code page 1251, not in UTF-8.
        const std::string cp1251 = "{\"schema_version\":1,\"texts\":{\"city\":\"\xCA\xE8\xBF\xE2\"}}";

        EXPECT_EQ( problem_of( cp1251 ), "the file is not valid UTF-8 text" );
        EXPECT_EQ( problem_of( R"({"schema_version":1,)" ), "the file is not valid JSON" );
        EXPECT_EQ( problem_of( R"([{"schema_version":1}])" ), "the file must hold one JSON object in { }" );
    }

    // A file whose name is not an ISO 639-1 code is skipped before it is
    // read.
    //
    TEST( Locales, SkipsAFileWithAnotherName )
    {
        const std::string problem = "the name must be an ISO 639-1 code and .json, such as en.json";
        for ( const char* name : { "english.json", "EN.json", "xx.json", "en-GB.json", "ук.json", "en.txt" } )
        {
            EXPECT_EQ( problem_of( good_content, name ), problem ) << name;
        }
    }

    // A folder "Переклади Crème 🌐/locales" in the temporary folder of the
    // system. It is removed before and after each test.
    //
    class LocaleFolder : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            root_ = std::filesystem::temp_directory_path() / "evc-locales-test" / path_from_utf8( "Переклади Crème 🌐" );
            remove_root();
            folder_ = root_ / "locales";
            std::filesystem::create_directories( folder_ );
        }

        void TearDown() override
        {
            remove_root();
        }

        // Writes the bytes to a new file of the folder.
        //
        void write_file( const std::string& name, const std::string& content ) const
        {
            std::ofstream stream( folder_ / path_from_utf8( name ), std::ios::binary );
            stream << content;
        }

        // The line of the log about the file of the folder that is skipped.
        //
        std::string skipped( const std::string& name, const std::string& problem ) const
        {
            return "translation file " + path_to_utf8( folder_ / path_from_utf8( name ) ) + " is skipped: " + problem;
        }

        // Removes the folder of the tests with everything in it.
        //
        void remove_root() const
        {
            std::error_code error;
            std::filesystem::remove_all( root_.parent_path(), error );
        }

        std::filesystem::path root_;
        std::filesystem::path folder_;
    };

    // The good files give their languages, sorted; each skipped file
    // gives a line with its path and its reason, also in a folder with
    // letters of any language; files that are not *.json and subfolders
    // are left alone.
    //
    TEST_F( LocaleFolder, GivesTheLanguagesOfTheGoodFiles )
    {
        write_file( "uk.json", good_content );
        write_file( "en.json", good_content );
        write_file( "de.json", R"({"schema_version":2,"texts":{}})" );
        write_file( "fr.json", "{\"schema_version\":1,\"texts\":{\"a\":\"\xE9\"}}" );
        write_file( "english.json", good_content );
        write_file( "notes.txt", "not a translation" );
        std::filesystem::create_directories( folder_ / "ru.json" );

        const Locales locales = read_locales( folder_ );

        EXPECT_EQ( locales.languages, ( std::vector<std::string>{ "en", "uk" } ) );
        EXPECT_EQ(
            locales.problems,
            ( std::vector<std::string>{
                skipped( "de.json", "schema_version is 2, not 1" ),
                skipped( "english.json", "the name must be an ISO 639-1 code and .json, such as en.json" ),
                skipped( "fr.json", "the file is not valid UTF-8 text" ) } ) );
    }

    // A folder that is not there gives no language and one line.
    //
    TEST_F( LocaleFolder, GivesNoLanguageWithoutTheFolder )
    {
        const std::filesystem::path missing = root_ / "missing";

        const Locales locales = read_locales( missing );

        EXPECT_TRUE( locales.languages.empty() );
        EXPECT_EQ(
            locales.problems,
            ( std::vector<std::string>{
                "the folder of translations " + path_to_utf8( missing ) +
                " does not exist or cannot be read, so no language is available" } ) );
    }
}  // namespace
