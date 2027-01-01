#!/bin/sh

# Stops a commit that would put a secret of EV Charging Lab into git, then
# runs the mechanical checks of the staged files (tools/check.sh --staged:
# encoding, forbidden words, links, white space) and stops the commit when
# they find a problem.
#
# What counts as a secret here:
#   - the administrator token and other EVC_* tokens, passwords and keys;
#   - the security token of the ENTSO-E price API;
#   - the OCPP authorization key of a station, as "AuthorizationKey=..." or
#     as the OCPP JSON {"key": "AuthorizationKey", "value": "..."};
#   - a password inside a URL (ws, wss, http, https, postgres);
#   - GitHub and Atlassian tokens, private keys;
#   - any password, secret, token or API key written as a quoted value;
#   - files that hold secrets: .env, keys and certificates, a local folder
#     of secrets, the local settings of the coding assistant.
#
# The hook reads the staged version of every file the commit adds or changes,
# whole, as it will be committed. It prints the file and the line number,
# never the value.
#
# A value that is only a placeholder passes: "<token>", "${EVC_ADMIN_TOKEN}",
# or a value with "change-me", "example", "placeholder" or "your-" in it.
# Any other line with a fake value, such as one in a test, passes when it also
# holds the text "evc: not a secret".
#
# Install once after every clone, from the repository root:
#
#   cp tools/git-hooks/pre-commit.sh .git/hooks/pre-commit
#
# Exit codes: 0 the commit goes on; 1 the commit is stopped.

# The temporary files of the hook hold the staged lines that look like
# secrets, so they are readable only by the user who commits.
umask 077

marker='evc: not a secret'
placeholder='change-?me|example|placeholder|your[-_]'

# File names are taken literally (a name may hold "*", "?" or ":"), and names
# with letters outside ASCII are printed as they are, not in quotes.
GIT_LITERAL_PATHSPECS=1
export GIT_LITERAL_PATHSPECS

found=0

report() {
    if [ "$found" -eq 0 ]; then
        echo "Commit stopped: the staged files hold what looks like a secret."
    fi
    found=1
    echo "  $1"
}

# 1. Files that must never be committed. The name is compared in lower case,
#    so "TLS.PEM" is caught as well as "tls.pem". One awk reads all the
#    names: starting a program for each name is slow on Windows.

bad_files=$(git -c core.quotePath=false diff --cached --name-only --diff-filter=ACR |
    LC_ALL=C awk '
        {
            lower = tolower($0)
            if (lower ~ /(^|\/)\.env\.example$/) next
            if (lower ~ /(^|\/)\.env(\..*)?$/ ||
                lower ~ /\.(pem|key|p12|pfx|jks)$/ ||
                lower ~ /(^|\/)private\// ||
                lower == ".claude/settings.local.json" ||
                lower ~ /(^|\/)(id_rsa|id_ed25519)/)
                print
        }')

while IFS= read -r path; do
    if [ -n "$path" ]; then
        report "file that holds secrets: $path"
    fi
done <<EOF
$bad_files
EOF

# 2. Values inside the staged files.
#
# Each rule: a name, then "i" for a rule that ignores case or "-" for one that
# does not, then the extended regular expression. The patterns are written so
# that they do not match their own text, so this file is checked like any
# other.

rules='EVC token, password or key|-|EVC_[A-Z_]*(TOKEN|PASSWORD|KEY)[[:space:]]*[=:][[:space:]]*["'\'']?[A-Za-z0-9_+/=-]{12,}
ENTSO-E security token|i|(securityToken|ENTSOE_[A-Z_]*TOKEN)["'\'']?[[:space:]]*[=:][[:space:]]*["'\'']?[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}
OCPP authorization key|i|AuthorizationKey["'\'']?[[:space:]]*[,:=][[:space:]]*["'\'']?[0-9a-f]{16,}
OCPP authorization key|i|"key"[[:space:]]*:[[:space:]]*"AuthorizationKey".*"value"[[:space:]]*:[[:space:]]*"[0-9a-f]{16,}"
password inside a URL|i|(wss?|https?|postgres(ql)?)://[^/[:space:]:@]+:[^/[:space:]@]+@
GitHub token|-|(gh[oprsu]_[A-Za-z0-9]{36}|github_pat_[A-Za-z0-9_]{60,})
Atlassian token|-|ATATT[A-Za-z0-9_=-]{20,}
private key|-|-----BEGIN ([A-Z]+ )?PRIVATE KEY-----
quoted password, secret, token or API key|i|(password|passwd|secret|token|api_?key)["'\'']?[[:space:]]*[:=][[:space:]]*["'\''][^"'\''[:space:]$<{][^"'\''[:space:]]{11,}["'\'']'

work="${TMPDIR:-/tmp}/evc-pre-commit.$$"
staged_list="$work.files"
grep_output="$work.hits"
hit_places="$work.places"
hit_texts="$work.texts"
rule_lines="$work.lines"
git diff --cached --name-only -z --diff-filter=ACMR > "$staged_list"

# One "-e <pattern>" for every rule, in the order of the rules.
set --
while IFS='|' read -r name case_flag pattern; do
    set -- "$@" -e "$pattern"
done <<RULES
$rules
RULES

# search: runs git grep once over the staged files with the patterns of all
# rules and keeps every line that matches one of them. It ignores case, so
# it finds at least the lines of every rule; each rule then picks its own
# lines from them, with its own case, its marker and its placeholder.
# git grep exits with 1 when it finds nothing and above 1 on an error; an
# error makes xargs exit with 124 and the commit is stopped.
search() {
    xargs -0 sh -c '
        git -c core.quotePath=false grep --cached -n -z -I -E -i "$@"
        status=$?
        if [ "$status" -gt 1 ]; then
            exit 255
        fi
        exit 0
    ' sh "$@" -- < "$staged_list" > "$grep_output"
}

if [ -s "$staged_list" ]; then
    if ! search "$@"; then
        report "the search for secrets failed; check the hook"
    elif [ -s "$grep_output" ]; then
        # git grep prints "file NUL line NUL text". The places ("file:line")
        # and the texts go to two files, one line of each per hit, so line N
        # of the texts is the hit at line N of the places. LC_ALL=C makes
        # awk and grep read the text byte by byte, whatever its encoding.
        tr '\000' '\001' < "$grep_output" |
            LC_ALL=C awk -v places="$hit_places" -v texts="$hit_texts" '
                {
                    first = index($0, "\001")
                    rest = substr($0, first + 1)
                    second = index(rest, "\001")
                    print substr($0, 1, first - 1) ":" substr(rest, 1, second - 1) > places
                    print substr(rest, second + 1) > texts
                }'

        # Every hit that matches the pattern of a rule, holds no marker and
        # is no placeholder, as "<name of the rule>: file:line", in the
        # order of the rules and, inside a rule, in the order git grep found
        # them. One awk checks all the rules: a grep for each rule would
        # start two programs a rule, and starting a program is slow on
        # Windows. A rule that ignores case compares the text and the
        # patterns in lower case; the patterns hold no escapes such as \S,
        # whose meaning changes with the case. A rule line is split at its
        # first two "|" only, as the pattern may hold "|" itself.
        printf '%s\n' "$rules" > "$rule_lines"
        hits=$(LC_ALL=C awk -v marker="$marker" -v placeholder="$placeholder" '
            FILENAME == ARGV[1] {
                first = index($0, "|")
                rest = substr($0, first + 1)
                second = index(rest, "|")
                name[++rules] = substr($0, 1, first - 1)
                fold[rules] = substr(rest, 1, second - 1) == "i"
                pattern[rules] = substr(rest, second + 1)
                next
            }
            FILENAME == ARGV[2] { place[++places] = $0; next }
            { text[++texts] = $0 }
            END {
                for (r = 1; r <= rules; r++) {
                    p = fold[r] ? tolower(pattern[r]) : pattern[r]
                    m = fold[r] ? tolower(marker) : marker
                    h = fold[r] ? tolower(placeholder) : placeholder
                    for (k = 1; k <= texts; k++) {
                        t = fold[r] ? tolower(text[k]) : text[k]
                        if (t ~ p && t !~ m && t !~ h) print name[r] ": " place[k]
                    }
                }
            }
        ' "$rule_lines" "$hit_places" "$hit_texts") ||
            report "the search for secrets failed; check the hook"

        while IFS= read -r hit; do
            if [ -n "$hit" ]; then
                report "$hit"
            fi
        done <<HITS
$hits
HITS
    fi
fi

rm -f "$staged_list" "$grep_output" "$hit_places" "$hit_texts" "$rule_lines"

if [ "$found" -ne 0 ]; then
    echo "Remove the secret and stage the file again; keep secrets in environment variables."
    echo "For a fake value of a test, add \"$marker\" to its line."
    exit 1
fi

# 3. The mechanical checks of the staged files: encoding, forbidden words,
#    links, white space. The script is the one of the working tree that
#    commits: git runs a hook from its root, and all git worktrees of a
#    clone share one hooks folder, so a branch that does not hold the script
#    yet commits without these checks.

if [ -f tools/check.sh ]; then
    if ! sh tools/check.sh --staged; then
        echo "Commit stopped: the mechanical checks found a problem in the staged files."
        echo "Fix each file and line above and stage the files again."
        exit 1
    fi
fi
exit 0
