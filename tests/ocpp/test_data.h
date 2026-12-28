#pragma once

// The test data of OCPP 1.6J in tests/data/ocpp/1.6/: text files with one
// frame on each line, read by the tests of the messages and of the
// protocol.
//
//   valid-frames.txt     <frame>
//   invalid-calls.txt    <error code> <frame>
//   invalid-results.txt  <error code> <action> <frame>
//
// A line that starts with "#" is a note, and an empty line is skipped.
//

#include <cstddef>
#include <string>
#include <vector>

namespace ev_charging::ocpp::test_data
{
    // One line of a file, split into its words and the frame. The frame is
    // the rest of the line after the words, since a frame may hold spaces.
    //
    struct Line
    {
        int number = 0;                  // From 1, for the messages of the tests
        std::vector<std::string> words;  // The error code, the action ...
        std::string frame;               // The text of the frame
    };

    // Reads the lines of a file of the folder of the data, each with the
    // number of words before its frame. A line with fewer words fails the
    // test.
    //
    std::vector<Line> read_lines( const std::string& file_name, std::size_t word_count );
}  // namespace ev_charging::ocpp::test_data
