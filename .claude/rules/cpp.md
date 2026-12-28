---
paths:
  - "**/*.cpp"
  - "**/*.h"
  - "**/CMakeLists.txt"
  - "cmake/**"
---

# C++ Rules

The full rules are in `docs/CODING_STYLE.md`, section C++.

- C++17, no compiler warnings on GCC (Linux) and Visual Studio 2019.
- Headers are `.h`, never `.hpp`; they start with `#pragma once`. File names
  are `snake_case`. A new file is added to its `CMakeLists.txt` in the same
  change.
- Names: types `PascalCase`, interfaces `I` + `PascalCase`, functions,
  variables, constants and `enum class` values `snake_case`, namespaces
  `ev_charging::<module>`.
- `#include` order: own header, project headers, an empty line, the standard
  library; alphabetical inside each group.
- Formatting follows `.clang-format` (Allman braces, 4 spaces, `( x )`,
  `Type& x`, one parameter per line when they do not fit, the closing
  parenthesis at the end of the last parameter). The format-cpp hook runs
  clang-format after every write; braces around a single-line body are
  still written by hand.
- Comments stand above the code, in full sentences, and explain what and
  why. Every class and every function that is not obvious says what it does,
  what comes in and what goes out. A complex module starts with a diagram in
  a comment.
- No magic numbers: a named constant with a comment on where the value comes
  from. No commented-out code, no dead code.
- Modules depend one way: `domain` <- `application` <- `http`,
  `infrastructure` <- `composition`, and a thin `main` (`src/README.md`).
- A change of behaviour comes with its test.
- Text is UTF-8 in `std::string`; UTF-16 only at the Windows boundary
  (`wmain`, `_wgetenv`, `CreateProcessW`, other Windows API calls), converted
  in one place in `infrastructure`; never `main(argc, argv)`, `std::getenv`
  or `CreateProcessA` on Windows. Paths: `std::filesystem::u8path` in,
  `path.u8string()` out, never `path.string()` (loses letters or throws). Invalid UTF-8 is refused.
  Limits shown to people count code points. No case folding or sorting by
  language of text people read in C++; ASCII protocol names such as HTTP
  headers may be compared without regard to case. Tests with text use characters outside ASCII.
