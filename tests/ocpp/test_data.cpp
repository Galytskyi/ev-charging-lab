#include "test_data.h"

#include "infrastructure/paths.h"

#include <fstream>
#include <gtest/gtest.h>

namespace ev_charging::ocpp::test_data
{
    std::vector<Line> read_lines( const std::string& file_name, const std::size_t word_count )
    {
        // The folder of the data comes from the build, in UTF-8.
        const std::string path = std::string( EVC_OCPP_TEST_DATA_DIR ) + "/" + file_name;
        std::ifstream file( infrastructure::path_from_utf8( path ), std::ios::binary );
        EXPECT_TRUE( file.is_open() ) << "cannot open " << path;

        std::vector<Line> lines;
        std::string text;
        int number = 0;
        while ( std::getline( file, text ) )
        {
            ++number;
            if ( !text.empty() && text.back() == '\r' )
            {
                text.pop_back();
            }
            if ( text.empty() || text.front() == '#' )
            {
                continue;
            }

            Line line;
            line.number = number;
            std::size_t start = 0;
            for ( std::size_t word = 0; word < word_count; ++word )
            {
                const std::size_t space = text.find( ' ', start );
                if ( space == std::string::npos )
                {
                    ADD_FAILURE() << file_name << ":" << number << ": the line has fewer than " << word_count
                                  << " words before its frame";
                    break;
                }
                line.words.push_back( text.substr( start, space - start ) );
                start = space + 1;
            }
            line.frame = text.substr( start );
            lines.push_back( line );
        }
        EXPECT_FALSE( lines.empty() ) << file_name << " holds no frame";

        return lines;
    }
}  // namespace ev_charging::ocpp::test_data
