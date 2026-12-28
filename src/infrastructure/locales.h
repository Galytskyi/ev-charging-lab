#pragma once

// Reading the translation files of the page: one JSON file per language,
// named by the ISO 639-1 code of the language, for example uk.json in the
// folder ui/locales next to the program:
//
//   { "schema_version": 1, "texts": { "app.name": "EV Charging Lab", ... } }
//
//   folder --> every *.json file --> name an ISO 639-1 code? bytes UTF-8?
//          --> one JSON object? "schema_version" 1? --> an available language
//
// A broken translation file does not stop the service, unlike a broken
// station profile: the page shows English for a language it cannot read.
// The file is skipped, and the reason is given back for the log. Only the
// name and the version are checked here; the texts are read by the page.
//

#include <filesystem>
#include <string>
#include <vector>

namespace ev_charging::infrastructure
{
    // The version of the format of translation files this service reads,
    // the field "schema_version". A file of another version is skipped.
    //
    constexpr int locale_schema_version = 1;

    // One translation file: its path and its bytes.
    //
    struct LocaleFile
    {
        std::filesystem::path path;
        std::string content;
    };

    // Why the file cannot give a language, as a short phrase for the log:
    // "the name must be an ISO 639-1 code and .json, such as en.json",
    // "the file is not valid UTF-8 text", "schema_version is 2, not 1".
    // Empty when the file is good; its language is then the name of the
    // file without ".json".
    //
    std::string locale_file_problem( const LocaleFile& file );

    // What the folder of translations gives.
    //
    struct Locales
    {
        std::vector<std::string> languages;  // The codes of the good files, sorted
        std::vector<std::string> problems;   // One line for the log per skipped file, or for the folder
    };

    // Reads every file "*.json" of the folder, not of its subfolders;
    // other files are left alone. The folder may have letters of any
    // language in its path. A file that is not good is skipped, with a
    // line in problems that names the file and the reason:
    //
    //   translation file C:\evc\ui\locales\de.json is skipped: schema_version is 2, not 1
    //
    // A folder that is not there or cannot be read gives no language and
    // one line in problems.
    //
    Locales read_locales( const std::filesystem::path& folder );
}  // namespace ev_charging::infrastructure
