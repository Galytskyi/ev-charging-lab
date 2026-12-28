# Coding Style

A rule may be broken when there is a good reason; that is the exception, not the norm.

## 1. General Rules

- **Code is written for people.** Readability comes first. A reader who
  does not know the project, and is not an expert, understands from the file
  itself what the code does, where the data comes from and where it goes.
  Clear names, short functions, one function does one thing.
- **Code is well documented.** Every file, class and function that is not
  obvious has a comment: what it does, why it is done this way, what comes in
  and what goes out.
- **Comments explain on the spot** what the code does and why it does it this
  way. A comment is understood without reading any other document.
- **Comments and file headers refer to nothing that can change or
  disappear:** no document names, no section or item numbers ("see 1.2"), no
  task numbers, no commit hashes, no links to plans. Documents get renamed and
  renumbered, and hashes change when history is rewritten; the text says the
  thing itself, briefly. Commit messages follow the same rule; they may
  name the files the commit changes (see Commits below).
- **No copyright lines and no author signatures** in files.
- **No mention of the tools used to write the code** in code, comments
  or commits.
- **Code, comments and commits are in English**, in plain full sentences.
- **No commented-out code and no dead code.** Removed code stays in the git
  history.
- **No magic numbers.** A number gets a named constant with a comment on where
  the value comes from.

## 2. C++

### 2.1. Files

- C++17. Headers are `.h` (never `.hpp`), sources are `.cpp`.
- File names are `snake_case`: `station_manager.h`, `station_manager.cpp`.
- A header starts with `#pragma once`.
- A new file is added to its `CMakeLists.txt` in the same change.

### 2.2. Order of `#include`

1. The own header (in a `.cpp`).
2. Project headers, in alphabetical order.
3. An empty line, then the standard library, in alphabetical order.

```cpp
#include "application/station_manager.h"

#include "application/logging.h"
#include "domain/station.h"

#include <chrono>
#include <optional>
#include <string>
```

### 2.3. Names

| What | How | Example |
|---|---|---|
| Types, classes, structs, `enum class` | `PascalCase` | `StationState`, `StationManager` |
| Interfaces | `I` + `PascalCase` | `IContainerRuntime` |
| Functions, methods, variables | `snake_case` | `start_station`, `station_id` |
| Values of an `enum class` | `snake_case` | `StationState::charging` |
| Constants | `snake_case` | `heartbeat_timeout_seconds` |
| Namespaces | `snake_case`, nested | `ev_charging::application` |

### 2.4. Formatting

The rules below are in [.clang-format](../.clang-format) in the repository
root; `clang-format -i --style=file <file>` applies them, and the assistant
hook formats every `.cpp` and `.h` file it writes.

- Indent with 4 spaces, no tabs. The body of a `namespace` is indented too.
- Every brace on a line of its own (Allman style).
- Spaces inside parentheses: `start_station( id )`, `if ( ready )`,
  `for ( const Station& station : stations )`.
- Lines up to 120 characters. A long parameter list goes one parameter per
  line, and the closing parenthesis ends the line of the last parameter.
- An empty line before `return` when the function is longer than a few lines.
- Parameters the function does not change are `const`, also those passed by
  value.

```cpp
namespace ev_charging::application
{
    void finish_session(
        ChargingSession& session,
        const std::optional<std::int64_t>& energy_wh,
        const std::optional<std::string>& failure_message )
    {
        const bool completed = !failure_message && energy_wh;
        session.state = completed ? SessionState::completed : SessionState::failed;
    }
}
```

### 2.5. Comments

- A comment stands **above** the code, in full sentences, and ends with an
  empty `//` line.
- A short note on an `enum` value or a field goes at the end of its line.
- A complex module starts with a diagram in a comment: who calls whom and what
  is passed.

```cpp
// The states a station reports. "offline" is never sent by a station:
// the service derives it when no heartbeat came in time.
//
enum class StationState
{
    available,  // Connected and free, a car can start charging
    charging,   // A charging session is running
    faulted,    // The station reported an error and does not charge
    offline     // No heartbeat within heartbeat_timeout_seconds
};
```

A module diagram:

```cpp
//   StationManager
//       |
//       | StartRequest: image, station id, port
//       v
//   IContainerRuntime
//       |
//       v
//   StartResult: container id, or a problem
//
// Arguments are values and never a command line, so nothing a client sends
// can become shell syntax.
//
```

### 2.6. Structure

- Modules depend one way: `domain` (standard library only) ← `application` ←
  `http`, `infrastructure` ← `composition`.
- Internal functions of a `.cpp` live in an unnamed `namespace`.
- Third-party libraries are reached only through wrapper targets in CMake,
  never directly.
- The build has no warnings: MSVC `/W4 /WX`, GCC `-Wall -Wextra -Werror`.

## 3. JavaScript, HTML, CSS

- ES modules; a file starts with `"use strict";`.
- A file starts with a block comment: what the module is and what it holds.
- Indent with 2 spaces. Every brace on a line of its own, as in C++.
- Strings in double quotes, semicolons always.
- Functions and variables are `camelCase`, constants are `UPPER_SNAKE_CASE`.
- Large parts of a file are separated by headings:

```js
// =============================================================================
// Station list
// =============================================================================
```

- An empty `catch` is not allowed: it holds a comment on why the error can be
  ignored.

```js
function storeTheme(theme)
{
  try
  {
    localStorage.setItem(THEME_STORAGE_KEY, theme);
  }
  catch (error)
  {
    // Blocked storage only means the choice is not remembered.
  }
}
```

## 4. Scripts (shell, PowerShell, Python)

- A script starts with a comment: what it does, how to run it, what its exit
  codes mean.
- Shell: `set -euo pipefail`. PowerShell: `$ErrorActionPreference = "Stop"`.
- Paths and values are passed as arguments, never glued into a command string.
- Scripts read and write UTF-8 without a byte order mark: Python opens files
  with `encoding="utf-8"`. PowerShell reads with `Get-Content -Encoding UTF8`
  (without it Windows PowerShell 5.1 reads in the local code page) and writes
  with
  `[System.IO.File]::WriteAllText(path, text, [System.Text.UTF8Encoding]::new($false))`
  and a full path, since `-Encoding UTF8` in 5.1 adds a byte order mark and
  .NET resolves a relative path against its own current folder.

## 5. Commits

```text
<What the commit does, in one short line>

<Description: what the commit changes, where, and why, in plain sentences.>
```

- In English.
- The first line is the title of the commit in every list of commits: short,
  it says what the commit does (`Add the route GET /health`,
  `CI: build and test on Linux`).
- The description follows after an empty line when the first line is not
  enough: what the commit changes, where, and why. For a mechanical commit
  the description holds the command, so the reviewer can repeat it.
- No commit hashes and no section numbers. The description may name the
  files the commit changes; it does not send the reader to other documents
  ("see the plan").

A commit is written for its reviewer. The reviewer reads the message and the
changes and sees at once what changed, where and why, and that nothing else
changed:

- **One action per commit:** "add a function and its test", "move the callers
  to the new function", "remove the old function".
- **Mechanical apart from manual.** A mechanical commit (a rename, a
  replacement over many files, formatting) holds only the result of one
  command, and its message holds the command, so the reviewer can repeat it.
  Hand edits after it go into the next commit.
- **A move apart from a change.** Code that moves to another file first moves
  unchanged in one commit; the changes follow in the next one.
- **New first, then the switch, then the cleanup.**
- **Small.** A hand-written commit stays within about 200-300 changed lines;
  a bigger change is split by file or by step.
- **The task ends with a build without errors or warnings and all tests
  passing;** from scratch only when the compiler or the preset changed. A single
  commit inside the task need not build on its own.
- The description is wrapped at about 72 characters, like the rest of the
  message: a long line is hard to read in every list of commits.
- No author signatures and no `Co-Authored-By` lines.
- Secrets (`.env`, keys, tokens) never reach git.

Example:

```text
Answer GET /health with {"status":"ok"}

Add the route GET /health to the HTTP server. It answers 200 with
{"status":"ok"} as soon as the service is listening, so a person or a
container check can see that the service is up. The route reads no settings
and touches no stations.
```

## 6. Text and Encoding

The interface speaks several languages: English and Ukrainian first,
Russian, French and German later. Text that people read (addresses,
messages, display names, translations) can hold any letter of these
languages and any other character. Text is never assumed to be ASCII.

Identifiers that become names of containers, processes or files, such as
the station `name`, are ASCII on purpose: container tools and file systems
do not all accept other letters. Such a field says so in its description.

- **Every text file is UTF-8 without a byte order mark:** sources,
  documents, scripts, JSON, translations, station profiles, configuration.
  PowerShell scripts (`.ps1`) are the exception: they hold ASCII only,
  because Windows PowerShell 5.1 reads a file without a byte order mark in
  the local code page.
- **Inside the program text is UTF-8 in `std::string`.** `std::wstring` and
  UTF-16 appear only at the boundaries where Windows gives or takes text:
  the command line (`wmain`), environment variables (`_wgetenv`), starting
  a process (`CreateProcessW`) and every other Windows API call. The
  conversion lives in one place, in `infrastructure`; the narrow forms
  (`main(argc, argv)`, `std::getenv`, `CreateProcessA`) are not used on
  Windows, because they pass text in the local code page.
- **The compiler reads sources as UTF-8:** Visual Studio gets the option
  `/utf-8`; GCC reads UTF-8 by default.
- **A path may hold any letter.** A path is a `std::filesystem::path`, made
  from UTF-8 text with `std::filesystem::u8path` and turned back into text
  with `path.u8string()`. `path(std::string)` and `path.string()` use the
  local code page on Windows: they lose letters or throw. Both calls live in one helper,
  since C++20 replaces them.
- **Text that leaves the program is UTF-8:** JSON answers, the page
  (`<meta charset="utf-8">`), logs, the database (encoding `UTF8`). On
  Windows the service calls `SetConsoleOutputCP(CP_UTF8)` at start, so the
  console shows the letters, and puts the old code page back on exit,
  because the console is shared with the shell that started it.
- **Text that comes in is checked:** a request body or a file that is not
  valid UTF-8 is refused (HTTP 400 for a request), never repaired silently.
- **A character is a Unicode code point.** Limits count characters, not
  bytes, when people see them ("up to 200 characters"); a limit in bytes
  says that it is in bytes. PostgreSQL counts code points the same way; the
  page counts with `[...text].length`, not `text.length`, and does not rely
  on `maxlength` of a field: both count UTF-16 units.
- **Text is never cut in the middle of a character.** Where the service has
  to shorten text, it cuts between code points, never between bytes; such a
  cut may still split a letter written with a combining mark or an emoji
  made of several code points. Text shortened for people to read is cut on
  the page by graphemes, with `Intl.Segmenter`.
- **C++ does no upper and lower case and no sorting by language of text
  people read.** Comparing ASCII names of a protocol without regard to case,
  such as HTTP header names, is fine. Case and sorting of text people read
  are done on the page with `Intl` in JavaScript, and by the collation of the
  database once there is one.
- **Tests use characters outside ASCII.** A test with text holds Ukrainian,
  Russian and French letters and one character outside the Basic
  Multilingual Plane, for example `Київ`, `Подъезд`, `Crème brûlée`, `🔌`;
  a test with paths uses such a path too.
