// Tests how a request for a page file becomes its reply, without a disk:
// which paths are refused before any file is read, the Content-Type of
// each kind of file, and the replies with a file and without one. The
// files come from a map that stands for the page folder.
//

#include "http/replies.h"
#include "http/static_files.h"

#include <gtest/gtest.h>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

namespace
{
    using ev_charging::http::content_type_of;
    using ev_charging::http::page_file_path;
    using ev_charging::http::page_file_reply;
    using ev_charging::http::ReadPageFile;
    using ev_charging::http::Reply;

    // A page folder in memory: the files by their relative paths. Every
    // path it is asked for is kept, so a test sees what was read.
    //
    class FakeFolder
    {
    public:
        FakeFolder()
        {
            files_["index.html"] = "<p>page</p>";
            files_["Київ/🔌.png"] = std::string( "\x89PNG\0\x01", 6 );
        }

        // The function that reads a file of this folder.
        //
        ReadPageFile reader()
        {
            return [this]( const std::string& relative_path ) -> std::optional<std::string>
            {
                asked_.push_back( relative_path );
                const auto file = files_.find( relative_path );
                if ( file == files_.end() )
                {
                    return std::nullopt;
                }

                return file->second;
            };
        }

        // The paths the folder was asked for, in order.
        //
        const std::vector<std::string>& asked() const
        {
            return asked_;
        }

    private:
        std::map<std::string, std::string> files_;
        std::vector<std::string> asked_;
    };

    // The folder itself is served by its index.html.
    //
    TEST( PageFilePath, GivesTheIndexForTheFolder )
    {
        EXPECT_EQ( page_file_path( "" ), "index.html" );
        EXPECT_EQ( page_file_path( "locales/" ), "locales/index.html" );
    }

    // A path of plain parts is kept as it is, letters of any language too.
    //
    TEST( PageFilePath, KeepsAPathOfPlainParts )
    {
        EXPECT_EQ( page_file_path( "app.js" ), "app.js" );
        EXPECT_EQ( page_file_path( "locales/uk.json" ), "locales/uk.json" );
        EXPECT_EQ( page_file_path( "Київ Подъезд Crème/🔌.svg" ), "Київ Подъезд Crème/🔌.svg" );
        EXPECT_EQ( page_file_path( "..hidden/a..b.css" ), "..hidden/a..b.css" );
    }

    // Every path that could leave the folder, or name something else than
    // a file in it, is refused.
    //
    TEST( PageFilePath, RefusesAPathThatCouldLeaveTheFolder )
    {
        const std::vector<std::string> refused = {
            "..",
            "../CMakeLists.txt",
            "../",
            "a/../../CMakeLists.txt",
            "a/..",
            "./index.html",
            "a/./b.js",
            "/etc/passwd",
            "a//b.js",
            "..\\CMakeLists.txt",
            "a\\b.js",
            "C:/Windows/win.ini",
            "C:index.html",
            "index.html::$DATA",
            std::string( "index.html\0.png", 15 ),
            "index\n.html",
            "index\x7F.html",
        };

        for ( const std::string& path : refused )
        {
            EXPECT_FALSE( page_file_path( path ).has_value() ) << "the path \"" << path << "\" is taken";
        }
    }

    // Each kind of file the page uses has its type; the extension is
    // compared without regard to case.
    //
    TEST( ContentType, GivesTheTypeOfEachKindOfFile )
    {
        EXPECT_EQ( content_type_of( "index.html" ), "text/html; charset=utf-8" );
        EXPECT_EQ( content_type_of( "app.js" ), "text/javascript; charset=utf-8" );
        EXPECT_EQ( content_type_of( "styles.css" ), "text/css; charset=utf-8" );
        EXPECT_EQ( content_type_of( "locales/en.json" ), "application/json; charset=utf-8" );
        EXPECT_EQ( content_type_of( "Київ/🔌.svg" ), "image/svg+xml" );
        EXPECT_EQ( content_type_of( "vendor/LOGO.PNG" ), "image/png" );
    }

    // A file of another kind, or without an extension, is bytes that a
    // browser does not run; a dot in a folder name is not an extension.
    //
    TEST( ContentType, GivesBytesForAnyOtherFile )
    {
        EXPECT_EQ( content_type_of( "README.md" ), "application/octet-stream" );
        EXPECT_EQ( content_type_of( "LICENSE" ), "application/octet-stream" );
        EXPECT_EQ( content_type_of( "v1.2/LICENSE" ), "application/octet-stream" );
        EXPECT_EQ( content_type_of( "page.html.exe" ), "application/octet-stream" );
    }

    // A file that exists: 200, its bytes as they are, its type, and the
    // header that stops a browser from guessing another type.
    //
    TEST( PageFileReply, GivesTheFileWithItsType )
    {
        FakeFolder folder;

        const Reply index = page_file_reply( "", folder.reader() );
        EXPECT_EQ( index.status, 200 );
        EXPECT_EQ( index.content_type, "text/html; charset=utf-8" );
        EXPECT_EQ( index.body, "<p>page</p>" );
        ASSERT_EQ( index.headers.size(), 1U );
        EXPECT_EQ( index.headers[0].first, "X-Content-Type-Options" );
        EXPECT_EQ( index.headers[0].second, "nosniff" );

        const Reply image = page_file_reply( "Київ/🔌.png", folder.reader() );
        EXPECT_EQ( image.status, 200 );
        EXPECT_EQ( image.content_type, "image/png" );
        EXPECT_EQ( image.body, std::string( "\x89PNG\0\x01", 6 ) );
    }

    // A file the folder does not have: 404 file_not_found, with the path
    // of the request in the message.
    //
    TEST( PageFileReply, AnswersAMissingFileWith404 )
    {
        FakeFolder folder;

        const Reply reply = page_file_reply( "missing.js", folder.reader() );

        EXPECT_EQ( reply.status, 404 );
        EXPECT_EQ( reply.content_type, "application/json; charset=utf-8" );
        EXPECT_EQ( reply.body, R"({"error":{"code":"file_not_found","message":"The page has no file missing.js."}})" );
    }

    // A path that could leave the folder is 404 like a missing file, and
    // the folder is never asked for it.
    //
    TEST( PageFileReply, RefusesALeavingPathWithoutReadingIt )
    {
        FakeFolder folder;

        const Reply reply = page_file_reply( "../CMakeLists.txt", folder.reader() );

        EXPECT_EQ( reply.status, 404 );
        const nlohmann::json body = nlohmann::json::parse( reply.body );
        EXPECT_EQ( body["error"]["code"], "file_not_found" );
        EXPECT_TRUE( folder.asked().empty() );
    }
}  // namespace
