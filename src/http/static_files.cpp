#include "http/static_files.h"

#include <array>
#include <cstddef>
#include <utility>

namespace ev_charging::http
{
    namespace
    {
        // The file a folder is served by, when a path names the folder.
        //
        constexpr std::string_view folder_file = "index.html";

        // The type of a file whose extension is not in the table below:
        // bytes the browser saves and never shows or runs.
        //
        constexpr std::string_view unknown_type = "application/octet-stream";

        // The Content-Type of each extension the page uses. The extensions
        // are in lower case.
        //
        constexpr std::array<std::pair<std::string_view, std::string_view>, 6> content_types = { {
            { "html", "text/html; charset=utf-8" },
            { "js", "text/javascript; charset=utf-8" },
            { "css", "text/css; charset=utf-8" },
            { "json", "application/json; charset=utf-8" },
            { "svg", "image/svg+xml" },
            { "png", "image/png" },
        } };

        // The code of the C0 control characters ends here; 127 is DEL, the
        // last control character of ASCII. Bytes of 128 and above belong
        // to letters in UTF-8 and are allowed.
        //
        constexpr unsigned char first_printable = 0x20;
        constexpr unsigned char delete_character = 0x7F;

        // True for one part of a path, between two "/", that names a file
        // or a folder inside its folder: not empty, not "." or "..", and
        // without "\" (a separator on Windows), ":" (a drive or a stream of
        // a file on Windows) and control characters.
        //
        bool is_safe_part( const std::string_view part )
        {
            if ( part.empty() || part == "." || part == ".." )
            {
                return false;
            }

            for ( const char character : part )
            {
                const auto code = static_cast<unsigned char>( character );
                if ( character == '\\' || character == ':' || code < first_printable || code == delete_character )
                {
                    return false;
                }
            }

            return true;
        }

        // The letter in lower case when it is an ASCII capital letter, the
        // character as it is otherwise. Extensions are ASCII, so no other
        // letter needs it.
        //
        char ascii_lower( const char character )
        {
            if ( character >= 'A' && character <= 'Z' )
            {
                return static_cast<char>( character - 'A' + 'a' );
            }

            return character;
        }
    }  // namespace

    std::optional<std::string> page_file_path( const std::string_view path_in_folder )
    {
        std::string path( path_in_folder );
        if ( path.empty() || path.back() == '/' )
        {
            path += folder_file;
        }

        std::size_t start = 0;
        while ( start <= path.size() )
        {
            std::size_t end = path.find( '/', start );
            if ( end == std::string::npos )
            {
                end = path.size();
            }

            if ( !is_safe_part( std::string_view( path ).substr( start, end - start ) ) )
            {
                return std::nullopt;
            }

            start = end + 1;
        }

        return path;
    }

    std::string_view content_type_of( const std::string_view file_path )
    {
        const std::size_t last_slash = file_path.rfind( '/' );
        const std::string_view name =
            last_slash == std::string_view::npos ? file_path : file_path.substr( last_slash + 1 );
        const std::size_t dot = name.rfind( '.' );
        if ( dot == std::string_view::npos )
        {
            return unknown_type;
        }

        std::string extension;
        for ( const char character : name.substr( dot + 1 ) )
        {
            extension += ascii_lower( character );
        }

        for ( const auto& [known_extension, type] : content_types )
        {
            if ( extension == known_extension )
            {
                return type;
            }
        }

        return unknown_type;
    }

    Reply page_file_reply( const std::string_view path_in_folder, const ReadPageFile& read_file )
    {
        const std::string not_found_message = "The page has no file " + std::string( path_in_folder ) + ".";

        const std::optional<std::string> file_path = page_file_path( path_in_folder );
        if ( !file_path )
        {
            return error_reply( status_not_found, "file_not_found", not_found_message );
        }

        std::optional<std::string> content = read_file( *file_path );
        if ( !content )
        {
            return error_reply( status_not_found, "file_not_found", not_found_message );
        }

        Reply reply;
        reply.content_type = std::string( content_type_of( *file_path ) );
        reply.body = std::move( *content );
        // The browser takes the type above as it is and does not guess
        // another one from the bytes, so a file is never run as a script
        // it was not served as.
        reply.headers.emplace_back( "X-Content-Type-Options", "nosniff" );

        return reply;
    }
}  // namespace ev_charging::http
