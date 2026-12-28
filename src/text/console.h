#pragma once

namespace ev_charging::text
{
    // Keeps the console in UTF-8 while the service runs.
    //
    // The service writes UTF-8. A Windows console shows bytes in its output
    // code page, which is a local one by default, so letters outside it
    // would appear as other letters or question marks. While an object of
    // this class lives, the console's output code page is UTF-8; when it
    // ends, and when the console stops the service with Ctrl+C, Ctrl+Break
    // or by being closed, the code page the console had before comes back,
    // because the console is shared with the shell that started the
    // service.
    //
    // A process without a console, and every process on Linux, where the
    // terminal reads UTF-8 already, is left as it is. Make one object, at
    // the start of the program.
    //
    class Utf8Console
    {
    public:
        Utf8Console();
        ~Utf8Console();

        Utf8Console( const Utf8Console& ) = delete;
        Utf8Console& operator=( const Utf8Console& ) = delete;
    };
}  // namespace ev_charging::text
