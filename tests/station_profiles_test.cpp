// Tests that the station profiles are read from their folder: the built-in
// profiles of the repository pass and come in their fixed order, and each
// way a file can be wrong stops the reading with a message that names the
// file and, where one field is wrong, the field. The folder of the tests
// has letters of several languages and an emoji in its path.
//

#include "infrastructure/paths.h"
#include "infrastructure/station_profiles.h"

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <string>
#include <system_error>
#include <vector>

namespace
{
    using ev_charging::infrastructure::parse_station_profile;
    using ev_charging::infrastructure::parse_station_profiles;
    using ev_charging::infrastructure::path_from_utf8;
    using ev_charging::infrastructure::path_to_utf8;
    using ev_charging::infrastructure::ProfileFile;
    using ev_charging::infrastructure::read_station_profiles;
    using ev_charging::infrastructure::StationProfilesError;

    // A valid profile file of the id ac-7-type2, with a title in Ukrainian.
    //
    const std::string valid_content = R"({
        "schema_version": 1,
        "id": "ac-7-type2",
        "title": "Настінна станція, 1 × Type 2, 7.4 кВт",
        "current": "ac",
        "max_station_power_kw": 7.4,
        "protocol": "ocpp1.6",
        "connectors": [ { "id": 1, "type": "type2", "max_power_kw": 7.4 } ]
    })";

    // The valid content with one piece of text replaced by another; the
    // test fails when the piece is not there.
    //
    std::string valid_content_with( const std::string& piece, const std::string& replacement )
    {
        std::string content = valid_content;
        const std::size_t place = content.find( piece );
        EXPECT_NE( place, std::string::npos ) << piece;
        if ( place != std::string::npos )
        {
            content.replace( place, piece.size(), replacement );
        }

        return content;
    }

    // The message the reading of one file at the path gives, or "no error".
    //
    std::string parse_error( const std::string& content, const std::string& file_name = "ac-7-type2.json" )
    {
        try
        {
            parse_station_profile( ProfileFile{ path_from_utf8( "profiles/" + file_name ), content } );
        }
        catch ( const StationProfilesError& error )
        {
            return error.what();
        }

        return "no error";
    }

    // The start of the message about the file profiles/<file_name>.
    //
    std::string prefix_of( const std::string& file_name = "ac-7-type2.json" )
    {
        return "station profile " + path_to_utf8( path_from_utf8( "profiles/" + file_name ) ) + ": ";
    }

    // A valid file gives its profile, with every field.
    //
    TEST( StationProfiles, ReadsEveryFieldOfAValidFile )
    {
        const ev_charging::domain::StationProfile profile =
            parse_station_profile( ProfileFile{ path_from_utf8( "profiles/ac-7-type2.json" ), valid_content } );

        EXPECT_EQ( profile.id, "ac-7-type2" );
        EXPECT_EQ( profile.title, "Настінна станція, 1 × Type 2, 7.4 кВт" );
        EXPECT_EQ( profile.current, ev_charging::domain::Current::ac );
        EXPECT_DOUBLE_EQ( profile.max_station_power_kw, 7.4 );
        EXPECT_EQ( profile.protocol, ev_charging::domain::Protocol::ocpp_1_6 );
        ASSERT_EQ( profile.connectors.size(), 1U );
        EXPECT_EQ( profile.connectors[0].id, 1 );
        EXPECT_EQ( profile.connectors[0].type, ev_charging::domain::ConnectorType::type2 );
        EXPECT_DOUBLE_EQ( profile.connectors[0].max_power_kw, 7.4 );
    }

    // A profile written as text, as the service gives it to a station, has
    // the schema version first and is read back with every field, a title
    // in Ukrainian and a power with a fraction included.
    //
    TEST( StationProfiles, WritesAProfileAsTheTextOfAFile )
    {
        const ev_charging::domain::StationProfile written =
            parse_station_profile( ProfileFile{ path_from_utf8( "profiles/ac-7-type2.json" ), valid_content } );

        const std::string text = ev_charging::infrastructure::station_profile_text( written );
        EXPECT_EQ( text.rfind( R"({"schema_version":1,"id":"ac-7-type2",)", 0 ), 0U ) << text;

        const ev_charging::domain::StationProfile read =
            parse_station_profile( ProfileFile{ path_from_utf8( "ac-7-type2.json" ), text } );
        EXPECT_EQ( read.title, written.title );
        EXPECT_EQ( read.current, written.current );
        EXPECT_DOUBLE_EQ( read.max_station_power_kw, 7.4 );
        EXPECT_EQ( read.protocol, written.protocol );
        ASSERT_EQ( read.connectors.size(), 1U );
        EXPECT_EQ( read.connectors[0].type, written.connectors[0].type );
        EXPECT_DOUBLE_EQ( read.connectors[0].max_power_kw, 7.4 );
    }

    // Bytes that are not UTF-8 are refused before anything else.
    //
    TEST( StationProfiles, RefusesAFileThatIsNotUtf8 )
    {
        const std::string content = valid_content_with( "Настінна", "\xD0\x9D\xFF" );

        EXPECT_EQ( parse_error( content ), prefix_of() + "the file is not valid UTF-8 text" );
    }

    // Text that is not JSON, and JSON that is not one object, are refused.
    //
    TEST( StationProfiles, RefusesAFileThatIsNotAJsonObject )
    {
        EXPECT_EQ( parse_error( "{ \"id\": " ).rfind( prefix_of() + "the file is not valid JSON: ", 0 ), 0U );
        EXPECT_EQ( parse_error( "[ 1, 2 ]" ), prefix_of() + "the file must hold one JSON object in { }" );
    }

    // A schema version other than 1, or none, is refused.
    //
    TEST( StationProfiles, RefusesAnUnknownOrMissingSchemaVersion )
    {
        EXPECT_EQ(
            parse_error( valid_content_with( "\"schema_version\": 1", "\"schema_version\": 2" ) ),
            prefix_of() + "schema_version: 2 is not a version this service reads (1)" );
        EXPECT_EQ(
            parse_error( valid_content_with( "\"schema_version\": 1,", "" ) ),
            prefix_of() + "schema_version: the field is missing" );
    }

    // A missing field and a field of the wrong type name the field, a field
    // of a connector with its place.
    //
    TEST( StationProfiles, NamesAMissingFieldAndAFieldOfTheWrongType )
    {
        EXPECT_EQ(
            parse_error( valid_content_with( "\"current\": \"ac\",", "" ) ),
            prefix_of() + "current: the field is missing" );
        EXPECT_EQ(
            parse_error( valid_content_with( "\"max_station_power_kw\": 7.4", "\"max_station_power_kw\": \"7.4\"" ) ),
            prefix_of() + "max_station_power_kw: the value must be a number" );
        EXPECT_EQ(
            parse_error( valid_content_with( "{ \"id\": 1,", "{ \"id\": 1.5," ) ),
            prefix_of() + "connectors[0].id: the value must be a whole number" );
        EXPECT_EQ(
            parse_error( valid_content_with( "\"type\": \"type2\"", "\"type\": 2" ) ),
            prefix_of() + "connectors[0].type: the value must be text in quotes" );
    }

    // A rule of the domain that a file breaks names the file and the field.
    //
    TEST( StationProfiles, NamesTheFileAndTheFieldOfABrokenRule )
    {
        EXPECT_EQ(
            parse_error( valid_content_with( "\"max_power_kw\": 7.4", "\"max_power_kw\": 0" ) ),
            prefix_of() + "connectors[0].max_power_kw: 0 is not above zero" );
        EXPECT_EQ(
            parse_error( valid_content_with( "\"type\": \"type2\"", "\"type\": \"type3\"" ) ),
            prefix_of() + "connectors[0].type: \"type3\" is not a connector type (type2, ccs2, chademo)" );
        EXPECT_EQ(
            parse_error( valid_content_with( "\"ocpp1.6\"", "\"ocpp1.6j\"" ) ),
            prefix_of() + "protocol: \"ocpp1.6j\" is not a protocol (ocpp1.6, ocpp2.0.1)" );
    }

    // The id must be the name of the file without ".json".
    //
    TEST( StationProfiles, RefusesAnIdThatIsNotTheNameOfTheFile )
    {
        EXPECT_EQ(
            parse_error( valid_content, "ac-7.json" ),
            prefix_of( "ac-7.json" ) + "id: \"ac-7-type2\" must be the name of the file without .json" );
    }

    // A field this version does not know is ignored, so a new optional
    // field keeps the format version.
    //
    TEST( StationProfiles, IgnoresAFieldItDoesNotKnow )
    {
        EXPECT_EQ(
            parse_error( valid_content_with( "\"schema_version\": 1,", "\"schema_version\": 1, \"price\": 0.5," ) ),
            "no error" );
    }

    // Two files with the same id are refused, and the message names both.
    //
    TEST( StationProfiles, RefusesTheSameIdInTwoFiles )
    {
        const std::filesystem::path first = path_from_utf8( "one/ac-7-type2.json" );
        const std::filesystem::path second = path_from_utf8( "two/ac-7-type2.json" );
        try
        {
            parse_station_profiles( { ProfileFile{ first, valid_content }, ProfileFile{ second, valid_content } } );
            FAIL() << "the same id was taken twice";
        }
        catch ( const StationProfilesError& error )
        {
            EXPECT_EQ(
                std::string( error.what() ),
                "station profile " + path_to_utf8( second ) + ": id: \"ac-7-type2\" is also the id of " +
                    path_to_utf8( first ) );
        }
    }

    // A folder in the temporary folder of the system, under a name with
    // letters of several languages and an emoji. It is removed before and
    // after each test.
    //
    class StationProfileFolder : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            folder_ = std::filesystem::temp_directory_path() / "evc-station-profiles-test" /
                      path_from_utf8( "Київ Подъезд Crème 🔌" );
            remove_folder();
            std::filesystem::create_directories( folder_ );
        }

        void TearDown() override
        {
            remove_folder();
        }

        // Writes the text to a file of the folder.
        //
        void write_file( const std::string& name, const std::string& text ) const
        {
            std::ofstream stream( folder_ / path_from_utf8( name ), std::ios::binary );
            stream << text;
        }

        // The message the reading of the folder gives, or "no error".
        //
        std::string read_error() const
        {
            try
            {
                read_station_profiles( folder_ );
            }
            catch ( const StationProfilesError& error )
            {
                return error.what();
            }

            return "no error";
        }

        std::filesystem::path folder_;

    private:
        void remove_folder() const
        {
            std::error_code ignored;
            std::filesystem::remove_all( folder_.parent_path(), ignored );
        }
    };

    // The profiles of the repository, which the build copies next to the
    // program, are read, and come with AC first and by power.
    //
    TEST( StationProfiles, ReadsTheBuiltInProfilesInTheirOrder )
    {
        const std::vector<ev_charging::domain::StationProfile> profiles =
            read_station_profiles( path_from_utf8( EVC_BUILT_IN_PROFILES ) );

        std::vector<std::string> ids;
        for ( const ev_charging::domain::StationProfile& profile : profiles )
        {
            ids.push_back( profile.id );
        }
        const std::vector<std::string> expected = {
            "ac-7-type2", "ac-22-type2", "dc-50-multi", "dc-150-ccs2", "dc-350-hpc" };
        EXPECT_EQ( ids, expected );
    }

    // Files other than *.json are left alone.
    //
    TEST_F( StationProfileFolder, ReadsOnlyTheJsonFiles )
    {
        write_file( "ac-7-type2.json", valid_content );
        write_file( "README.md", "# Profiles" );
        write_file( "ac-7-type2.json.old", "not a profile" );

        EXPECT_EQ( read_error(), "no error" );
        EXPECT_EQ( read_station_profiles( folder_ ).size(), 1U );
    }

    // A broken file stops the reading with the path of the file, letters of
    // any language in it.
    //
    TEST_F( StationProfileFolder, NamesTheBrokenFileWithItsFolder )
    {
        write_file( "ac-7-type2.json", valid_content_with( "\"max_power_kw\": 7.4", "\"max_power_kw\": 0" ) );

        EXPECT_EQ(
            read_error(),
            "station profile " + path_to_utf8( folder_ / "ac-7-type2.json" ) +
                ": connectors[0].max_power_kw: 0 is not above zero" );
    }

    // A folder without profiles, and a folder that is not there, are
    // refused: the service cannot start a station without a profile.
    //
    TEST_F( StationProfileFolder, RefusesAnEmptyOrMissingFolder )
    {
        EXPECT_EQ(
            read_error(),
            "the folder of station profiles " + path_to_utf8( folder_ ) +
                " holds no profile; each profile is a file *.json" );

        std::filesystem::remove( folder_ );
        EXPECT_EQ(
            read_error(),
            "the folder of station profiles " + path_to_utf8( folder_ ) + " does not exist or cannot be read" );
    }
}  // namespace
