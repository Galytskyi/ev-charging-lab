#pragma once

// The files of the page: how a request for a file under /ui/ becomes the
// reply with that file.
//
//   GET /ui/app.js
//     | the part after /ui/: "app.js"; an empty part is "index.html"
//     v
//   page_file_path --> refused: a part "..", ".", an empty part, "\", ":"
//     |                or a control character --> 404 file_not_found
//     v
//   read the file "app.js" of the page folder --> none --> 404 file_not_found
//     |
//     v
//   200 with the bytes of the file and the type of its extension
//
// The path comes percent-decoded, so "%2e%2e" is already ".." here and is
// refused like it. This module only checks the text of the path; the
// function that reads the file checks again, on the disk, that the file is
// inside the page folder.
//

#include "http/replies.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace ev_charging::http
{
    // Reads one file of the page folder. relative_path is checked by
    // page_file_path: UTF-8, parts joined by "/", for example
    // "locales/en.json". Gives the bytes of the file, or nothing when the
    // folder has no such file.
    //
    using ReadPageFile = std::function<std::optional<std::string>( const std::string& relative_path )>;

    // The path of a file in the page folder for the part of a request path
    // after /ui/: "" and a part that ends with "/" get "index.html", the
    // file of a folder. Gives nothing for a path that could leave the
    // folder or name something other than a file in it: a part that is
    // empty, "." or "..", or a part with "\", ":" or a control character.
    //
    std::optional<std::string> page_file_path( std::string_view path_in_folder );

    // The Content-Type of a file by the extension of its name, compared
    // without regard to case: html, js, css, json, svg and png have their
    // types, the text ones with "; charset=utf-8"; any other file is
    // "application/octet-stream", so a browser never runs it.
    //
    std::string_view content_type_of( std::string_view file_path );

    // The reply to a request for a file of the page: path_in_folder is the
    // part of the request path after /ui/. 200 with the file, or 404
    // file_not_found when the path is refused or the file does not exist.
    //
    Reply page_file_reply( std::string_view path_in_folder, const ReadPageFile& read_file );
}  // namespace ev_charging::http
