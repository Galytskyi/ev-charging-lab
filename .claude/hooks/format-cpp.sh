#!/bin/sh

# A PostToolUse hook of the coding assistant for its file edits. After a
# .cpp or .h file is written or edited, it formats the file in place with
# clang-format and the rules of .clang-format in the repository root.
#
# The tool call comes as JSON on standard input; the hook takes the path of
# the file from it. Any other file passes unchanged.
#
# clang-format is taken from EVC_CLANG_FORMAT when that variable is set,
# then from PATH, then from the Visual Studio 2019 install that vswhere
# reports (Windows only). When none is found, the file is left as it is:
# formatting helps, it never blocks an edit. The hook always exits with
# code 0.

call=$(cat)

# The value of "file_path"; JSON writes a backslash of a Windows path twice.
file=$(printf '%s' "$call" | sed -n 's/.*"file_path" *: *"\([^"]*\)".*/\1/p' | sed 's/\\\\/\\/g')

case "$file" in
    *.cpp | *.h) ;;
    *) exit 0 ;;
esac

# Prints the path of the clang-format that comes with Visual Studio 2019,
# or nothing. vswhere.exe is the locator that the Visual Studio Installer
# puts in a fixed folder under "Program Files (x86)". The name of that
# environment variable holds parentheses, so the shell cannot expand it
# and it is read from the output of env. Version range 16.x is Visual
# Studio 2019; "-products *" also finds the Build Tools edition.
visual_studio_2019_clang_format()
{
    program_files=$(env | sed -n 's/^ProgramFiles(x86)=//p' | tr '\\' '/')
    [ -n "$program_files" ] || return 0

    vswhere="$program_files/Microsoft Visual Studio/Installer/vswhere.exe"
    [ -x "$vswhere" ] || return 0

    install=$("$vswhere" -latest -products '*' -version '[16.0,17.0)' -property installationPath 2>/dev/null | tr -d '\r' | tr '\\' '/')
    [ -n "$install" ] || return 0

    candidate="$install/VC/Tools/Llvm/x64/bin/clang-format.exe"
    [ -x "$candidate" ] && printf '%s\n' "$candidate"
    return 0
}

if [ -n "$EVC_CLANG_FORMAT" ]; then
    formatter="$EVC_CLANG_FORMAT"
elif command -v clang-format >/dev/null 2>&1; then
    formatter=clang-format
else
    formatter=$(visual_studio_2019_clang_format)
    [ -n "$formatter" ] || exit 0
fi

"$formatter" -i --style=file "$file" >/dev/null 2>&1
exit 0
