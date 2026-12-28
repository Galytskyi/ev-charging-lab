#pragma once

// Reading a file of one folder by a path that comes from outside, such as
// the path of a request, so that no path reads a file outside the folder.
//
// The folder and the file are both made canonical first: "..", "." and the
// links on the disk are resolved. The file is read only when its canonical
// path lies inside the canonical folder; "../secret.txt", an absolute path
// or a link that points out of the folder give nothing.
//
// Reading every file of one kind of a folder that the service owns, such
// as the descriptions of its MCP tools, which it reads at startup.
//

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ev_charging::infrastructure
{
    // Reads the file at relative_path inside folder. relative_path is UTF-8
    // with parts joined by "/", for example "locales/en.json"; the folder
    // may have letters of any language in its path. Gives the bytes of the
    // file, or nothing when the path leads out of the folder, or to no
    // file, or to something that is not a file, such as a folder. Throws
    // std::ios_base::failure when the file exists but cannot be read.
    //
    std::optional<std::string>
    read_file_in_folder( const std::filesystem::path& folder, std::string_view relative_path );

    // One file of a folder: its path and its bytes.
    //
    struct FolderFile
    {
        std::filesystem::path path;
        std::string content;
    };

    // Reads every file of the folder whose name ends with the extension,
    // such as ".json", and not the files of its subfolders. The files come
    // sorted by path, so the same folder gives the same order on every
    // system. Gives nothing when the folder does not exist or cannot be
    // listed. Throws std::ios_base::failure when a file cannot be read.
    //
    std::optional<std::vector<FolderFile>>
    read_files_of_folder( const std::filesystem::path& folder, std::string_view extension );
}  // namespace ev_charging::infrastructure
