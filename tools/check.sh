#!/bin/sh

# Mechanical checks of the files of EV Charging Lab, the same on every run.
#
# What is checked (binary files are skipped, and so are third_party/ and
# frontend/vendor/: those files belong to other projects and are kept
# exactly as they came):
#   - encoding: UTF-8 without a byte order mark, and lines end with LF; a
#     .ps1 file holds only ASCII (Windows PowerShell reads a file without a
#     byte order mark in the code page of the system);
#   - forbidden words: no line matches a pattern of tools/forbidden-words.txt
#     (copyright lines, author signatures, mentions of the tools that wrote
#     the code);
#   - links: every relative link of a Markdown file, "[text](target)" or
#     "[name]: target", leads to a file or folder that exists;
#   - git diff --check: no trailing white space, no space before a tab in
#     the indent, no blank line at the end of a file, no leftover conflict
#     markers;
#   - translations: every key of frontend/locales/en.json, the complete
#     English texts of the page, is also in every other translation file
#     frontend/locales/<code>.json, so no text of the page falls back to
#     English unseen. The files are read with one key on a line, as they
#     are written, and always whole, also with --staged.
#
# Usage, from anywhere inside the repository:
#
#   sh tools/check.sh            every line of every file of the repository
#   sh tools/check.sh --staged   the lines the next commit adds or changes
#                                (this is what the pre-commit hook runs); the
#                                links of every Markdown file and the keys
#                                of every translation file are still
#                                checked, since a commit that deletes or
#                                renames a file breaks the links to it in
#                                other files, and a key added to en.json
#                                is missing from the other files
#
# The files are read as git stores them (the staged version), so the line
# ends of the working copy do not matter and a change that is not staged is
# not seen. A link target is looked for in the working copy. Every failure
# is printed as "file:line: what is wrong". The result, what was checked and
# what failed, is written to out/runs/<date>_check/check.log
# (check-staged.log for --staged), which is not in git.
#
# The script starts as few programs as it can: one pass of git over the
# text, one over the links of the Markdown files, one of git diff --check,
# then one awk that sorts the results. Starting a program is slow on
# Windows, and the hook has to finish in a few seconds.
#
# Exit codes: 0 all checks passed; 1 some check failed; 2 wrong call or no
# repository.

# The logs and the temporary files of the script are readable only by the
# user who runs it.
umask 077

mode=all
case "${1:-}" in
    "") ;;
    --staged) mode=staged ;;
    *)
        echo "Usage: sh tools/check.sh [--staged]" >&2
        exit 2
        ;;
esac

# Git runs a hook from the root of the working tree, so the search for the
# root is needed only when a person runs the script from a subfolder.
if [ ! -e .git ]; then
    root=$(git rev-parse --show-toplevel 2> /dev/null) || {
        echo "tools/check.sh: not inside a git repository" >&2
        exit 2
    }
    cd "$root" || exit 2
fi

# Bytes are compared as bytes, whatever the language settings of the
# system.
LC_ALL=C
export LC_ALL

# The pre-commit hook takes file names literally; here the pathspecs keep
# their meaning, so that ":(exclude)third_party" leaves that folder out.
# The copies of other projects: the libraries of the program and those of
# the page.
unset GIT_LITERAL_PATHSPECS
skip=':(exclude)third_party'
skip_page=':(exclude)frontend/vendor'

# git with the names of files printed as they are, not in quotes, when they
# hold letters outside ASCII; the variable is split into words on purpose.
git_c="git -c core.quotePath=false"

words_file=tools/forbidden-words.txt
log_dir="out/runs/$(date +%Y-%m-%d)_check"
# The staged mode has a log of its own, so that a commit does not overwrite
# the result of a check of the whole repository.
if [ "$mode" = staged ]; then
    log="$log_dir/check-staged.log"
else
    log="$log_dir/check.log"
fi
if [ ! -d "$log_dir" ]; then
    mkdir -p "$log_dir" || exit 2
fi

work="${TMPDIR:-/tmp}/evc-check.$$"
patterns="$work.patterns"
pat_link="$work.link"
text_out="$work.text"
link_hits="$work.links"
bad_links="$work.badlinks"
diff_out="$work.diff"
errors_out="$work.errors"
locale_lines="$work.locales"
trap 'rm -f "$patterns" "$pat_link" "$text_out" "$link_hits" "$bad_links" "$diff_out" "$errors_out" "$locale_lines"' EXIT
: > "$text_out"
: > "$bad_links"
: > "$errors_out"
: > "$locale_lines"

# 1. The text to check. Git exits with 1 when git grep finds nothing; an
#    error shows on its error output, which is kept as a failure.
if [ "$mode" = staged ]; then
    # The lines the commit adds, as a diff with no lines of context. Binary
    # files show as one line "Binary files ... differ" and are skipped.
    $git_c diff --cached -U0 --no-color --no-ext-diff --no-textconv \
        --src-prefix=a/ --dst-prefix=b/ --diff-filter=ACMR -- . "$skip" "$skip_page" \
        > "$text_out" 2>> "$errors_out"
else
    # Every line that may be wrong, as "file:line:text": a byte outside
    # ASCII (the line is then checked for valid UTF-8), a CR, or a forbidden
    # word, ignoring case. The awk below decides which of them are failures.
    {
        printf '[\200-\377]\n'
        printf '[\015]\n'
        grep -v -e '^[[:space:]]*#' -e '^[[:space:]]*$' "$words_file"
    } > "$patterns"
    $git_c grep --cached -n -I -i -E -f "$patterns" -- . "$skip" "$skip_page" \
        > "$text_out" 2>> "$errors_out"
fi

# 2. The links of every Markdown file: "](target)" and "[name]: target".
printf '\\]\\([^)]*\\)\n^[[:space:]]*\\[[^]]+\\]:[[:space:]]+[^[:space:]]+\n' > "$pat_link"
$git_c grep --cached -n -I -o -E -f "$pat_link" -- '*.md' "$skip" "$skip_page" \
    > "$link_hits" 2>> "$errors_out"

# Each relative target is looked for next to its Markdown file; a part after
# "#" or "?" is not part of the file name. Only shell built-ins run here.
while IFS= read -r hit; do
    path=${hit%%:*}
    rest=${hit#*:}
    line=${rest%%:*}
    target=${rest#*:}
    case "$target" in
        "]("*)
            target=${target#\](}
            target=${target%)}
            ;;
        *)
            target=${target#*]:}
            ;;
    esac
    # Leading blanks, then the target up to the first blank (a title such as
    # "path "title"" may follow it), without the angle brackets of "<path>".
    while :; do
        case "$target" in
            " "* | "	"*) target=${target#?} ;;
            *) break ;;
        esac
    done
    target=${target%% *}
    target=${target%%"	"*}
    target=${target#<}
    target=${target%>}
    target=${target%%#*}
    target=${target%%\?*}
    case "$target" in
        "" | /* | *://* | mailto:* | tel:*) continue ;;
    esac
    dir=.
    case "$path" in
        */*) dir=${path%/*} ;;
    esac
    if [ ! -e "$dir/$target" ]; then
        echo "$path:$line: link to a file that does not exist: $target" >> "$bad_links"
    fi
done < "$link_hits"

# 3. White space and conflict markers, as git diff --check sees them: the
#    changes of the commit, or the whole content compared with the tree of
#    a repository with no files.
if [ "$mode" = staged ]; then
    $git_c diff --cached --check --diff-filter=ACMR -- . "$skip" "$skip_page" > "$diff_out" 2>&1
else
    empty_tree=$(git hash-object -t tree /dev/null)
    $git_c diff --cached --check "$empty_tree" -- . "$skip" "$skip_page" > "$diff_out" 2>&1
fi

# 4. Every line of every translation file, as "file:line:text"; the awk
#    below takes the keys from them.
$git_c grep --cached -n -I -E -e '^' -- 'frontend/locales/*.json' \
    > "$locale_lines" 2>> "$errors_out"

# 5. One awk sorts the results, prints the failures and writes the log. Its
#    input files, in this order: the list of forbidden words, the text of
#    step 1, the bad links, the output of git diff --check, the error
#    output of git and the lines of the translation files.
#    BINMODE=3 keeps the CR at the end of a line, which gawk on Windows
#    would otherwise drop; other awks ignore it.
awk -v BINMODE=3 -v mode="$mode" -v log_file="$log" -v words_file="$words_file" \
    -v english_file=frontend/locales/en.json '
    function fail(path, line, text) {
        # At most 5 failures of one kind in one file are told, so that one
        # bad file does not hide the others.
        if (count[path, text]++ < 5) failures[++errors] = path ":" line ": " text
    }

    # check: the checks of one line of text of a file.
    function check(path, line, text,    i, low) {
        if (path ~ /^(third_party|frontend\/vendor)\//) return
        if (path ~ /\.ps1$/) {
            if (text ~ /[\200-\377]/) fail(path, line, "a .ps1 file holds only ASCII")
        } else {
            if (line == 1 && text ~ /^\357\273\277/)
                fail(path, line, "byte order mark at the start of the file")
            else if (text !~ /^([\001-\177]|[\302-\337][\200-\277]|\340[\240-\277][\200-\277]|[\341-\354\356\357][\200-\277][\200-\277]|\355[\200-\237][\200-\277]|\360[\220-\277][\200-\277][\200-\277]|[\361-\363][\200-\277][\200-\277][\200-\277]|\364[\200-\217][\200-\277][\200-\277])*$/)
                fail(path, line, "not valid UTF-8")
            if (text ~ /\015/) fail(path, line, "holds a CR, lines must end with LF")
        }
        # The list of words is not checked against itself.
        if (path == words_file) return
        low = tolower(text)
        for (i = 1; i <= patterns; i++) {
            if (low ~ pattern[i]) {
                fail(path, line, "forbidden word (the patterns are in " words_file ")")
                return
            }
        }
    }

    # The forbidden words, compared in lower case; comments and empty lines
    # of the list are left out.
    FILENAME == ARGV[1] {
        if ($0 !~ /^[ \t]*(#|$)/) pattern[++patterns] = tolower($0)
        next
    }

    # The full mode: lines "file:line:text" of git grep.
    FILENAME == ARGV[2] && mode == "all" {
        first = index($0, ":")
        path = substr($0, 1, first - 1)
        rest = substr($0, first + 1)
        second = index(rest, ":")
        check(path, substr(rest, 1, second - 1), substr(rest, second + 1))
        next
    }

    # The staged mode: a diff with no lines of context. "+++ b/<file>" names
    # the file, "@@ -a,b +c,d @@" says that the next d added lines start at
    # line c, and an added line starts with "+".
    FILENAME == ARGV[2] {
        if (added > 0 && $0 ~ /^\+/) {
            check(path, line++, substr($0, 2))
            added--
        } else if ($0 ~ /^diff --git /) {
            added = 0
        } else if ($0 ~ /^\+\+\+ b\//) {
            path = substr($0, 7)
            # git ends the name with a tab when it holds a space.
            sub(/\t$/, "", path)
            files++
        } else if ($0 ~ /^@@ /) {
            range = $0
            sub(/^@@ -[0-9,]+ \+/, "", range)
            sub(/ @@.*$/, "", range)
            comma = index(range, ",")
            if (comma) {
                line = substr(range, 1, comma - 1) + 0
                added = substr(range, comma + 1) + 0
            } else {
                line = range + 0
                added = 1
            }
        }
        next
    }

    FILENAME == ARGV[3] { failures[++errors] = $0; next }

    # git diff --check prints "file:line: what is wrong", then the bad line
    # with "+" in front of it, which is not repeated here.
    FILENAME == ARGV[4] {
        if ($0 !~ /^\+/ && $0 !~ /^(third_party|frontend\/vendor)\//) failures[++errors] = $0
        next
    }

    FILENAME == ARGV[5] { failures[++errors] = "git: " $0; next }

    # The translation files: a line "<spaces>"<key>": ..." names a key.
    # The keys of en.json are kept in their order, with their lines; the
    # keys of the other files only by file.
    FILENAME == ARGV[6] {
        first = index($0, ":")
        path = substr($0, 1, first - 1)
        rest = substr($0, first + 1)
        second = index(rest, ":")
        line = substr(rest, 1, second - 1)
        text = substr(rest, second + 1)
        if (path != english_file && !(path in locale_seen)) {
            locale_seen[path] = 1
            locale_files[++locales] = path
        }
        if (text !~ /^[ \t]*"[^"]+"[ \t]*:/) next
        match(text, /"[^"]+"/)
        key = substr(text, RSTART + 1, RLENGTH - 2)
        if (path == english_file) {
            if (!(key in english_line)) english_keys[++keys] = key
            english_line[key] = line
        } else {
            has_key[path, key] = 1
        }
        next
    }

    # Every key of en.json that another translation file lacks. At most 5
    # are named for one file, then how many more there are.
    function check_translations(    i, k, path, missing) {
        for (i = 1; i <= locales; i++) {
            path = locale_files[i]
            missing = 0
            for (k = 1; k <= keys; k++) {
                if ((path, english_keys[k]) in has_key) continue
                if (++missing <= 5)
                    failures[++errors] = path ": the key \"" english_keys[k] "\" of " english_file ":" english_line[english_keys[k]] " has no text here"
            }
            if (missing > 5)
                failures[++errors] = path ": " missing - 5 " more keys of " english_file " have no text here"
        }
    }

    END {
        check_translations()
        if (mode == "all")
            checked = "every file of the repository"
        else
            checked = "the added lines of " files + 0 " staged files"
        print "Mechanical checks, mode: " mode > log_file
        print "Checked: " checked " (binary files, third_party/ and frontend/vendor/ are skipped)" > log_file
        print "Checks: UTF-8 without BOM, LF line ends, .ps1 only ASCII; forbidden words (" words_file "); relative links of every Markdown file; git diff --check; every key of " english_file " in the other translation files" > log_file
        if (errors) {
            print "Failed:" > log_file
            printf "Mechanical checks failed, errors: %d; the list is also in %s:\n", errors, log_file > "/dev/stderr"
            for (i = 1; i <= errors; i++) {
                print "  " failures[i] > log_file
                print "  " failures[i] > "/dev/stderr"
            }
        } else {
            print "Mechanical checks passed: " checked ", 0 errors (" log_file ")"
        }
        print "Errors: " errors + 0 > log_file
        exit errors ? 1 : 0
    }
' "$words_file" "$text_out" "$bad_links" "$diff_out" "$errors_out" "$locale_lines"
