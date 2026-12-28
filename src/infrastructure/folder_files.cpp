#include "infrastructure/folder_files.h"

#include "infrastructure/paths.h"

#include <algorithm>
#include <fstream>
#include <ios>
#include <iterator>
#include <system_error>
#include <utility>

namespace ev_charging::infrastructure
{
    namespace
    {
        // True when the path lies inside the folder, below it and not the
        // folder itself. Both are canonical, so their parts are compared
        // one by one: a folder "ui" does not hold "ui-old/x".
        //
        bool is_inside( const std::filesystem::path& folder, const std::filesystem::path& path )
        {
            const auto folder_parts = std::distance( folder.begin(), folder.end() );
            const auto path_parts = std::distance( path.begin(), path.end() );
            if ( path_parts <= folder_parts )
            {
                return false;
            }

            return std::equal( folder.begin(), folder.end(), path.begin() );
        }
    }  // namespace

    std::optional<std::string>
    read_file_in_folder( const std::filesystem::path& folder, const std::string_view relative_path )
    {
        // weakly_canonical resolves what exists on the disk and keeps the
        // rest as it is written, so a missing file still has a path that
        // can be compared; an error means the path cannot be resolved.
        std::error_code error;
        const std::filesystem::path canonical_folder = std::filesystem::weakly_canonical( folder, error );
        if ( error )
        {
            return std::nullopt;
        }

        // A folder that is not there, or an empty path, holds no files;
        // without this check an empty folder would read the files of the
        // current folder.
        if ( !std::filesystem::is_directory( canonical_folder, error ) )
        {
            return std::nullopt;
        }

        const std::filesystem::path file =
            std::filesystem::weakly_canonical( canonical_folder / path_from_utf8( relative_path ), error );
        if ( error || !is_inside( canonical_folder, file ) )
        {
            return std::nullopt;
        }

        if ( !std::filesystem::is_regular_file( file, error ) )
        {
            return std::nullopt;
        }

        std::ifstream stream( file, std::ios::binary );
        if ( !stream )
        {
            throw std::ios_base::failure( "the file " + path_to_utf8( file ) + " cannot be opened" );
        }

        std::string content( ( std::istreambuf_iterator<char>( stream ) ), std::istreambuf_iterator<char>() );
        if ( stream.bad() )
        {
            throw std::ios_base::failure( "the file " + path_to_utf8( file ) + " cannot be read" );
        }

        return content;
    }

    std::optional<std::vector<FolderFile>>
    read_files_of_folder( const std::filesystem::path& folder, const std::string_view extension )
    {
        std::vector<std::filesystem::path> paths;
        std::error_code error;
        for ( std::filesystem::directory_iterator entry( folder, error ), end; !error && entry != end;
              entry.increment( error ) )
        {
            if ( entry->path().extension() == path_from_utf8( extension ) && entry->is_regular_file( error ) )
            {
                paths.push_back( entry->path() );
            }
        }
        if ( error )
        {
            return std::nullopt;
        }
        std::sort( paths.begin(), paths.end() );

        std::vector<FolderFile> files;
        for ( const std::filesystem::path& path : paths )
        {
            std::ifstream stream( path, std::ios::binary );
            std::string content( ( std::istreambuf_iterator<char>( stream ) ), std::istreambuf_iterator<char>() );
            if ( !stream.is_open() || stream.bad() )
            {
                throw std::ios_base::failure( "the file " + path_to_utf8( path ) + " cannot be read" );
            }
            files.push_back( FolderFile{ path, std::move( content ) } );
        }

        return files;
    }
}  // namespace ev_charging::infrastructure
