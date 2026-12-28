#pragma once

// Paths and UTF-8 text.
//
// A path may hold any letter. Inside the service it is a
// std::filesystem::path; as text, in settings, logs and answers, it is UTF-8.
// The constructor path( std::string ) and path.string() read and write the
// text in the local code page on Windows, so they lose letters or throw.
// The two functions here are the only way between a path and text in the
// service; both use calls that C++20 replaces, so the change is made here
// alone.
//

#include <filesystem>
#include <string>
#include <string_view>

namespace ev_charging::infrastructure
{
    // Makes a path from UTF-8 text, for example "stations/Київ".
    //
    std::filesystem::path path_from_utf8( std::string_view text );

    // Gives a path as UTF-8 text, for a log line or an answer.
    //
    std::string path_to_utf8( const std::filesystem::path& path );

    // The folder that holds the program file of the running service, for
    // example the folder the service was copied to. Throws
    // std::system_error when the system does not tell the path.
    //
    std::filesystem::path program_folder();
}  // namespace ev_charging::infrastructure
