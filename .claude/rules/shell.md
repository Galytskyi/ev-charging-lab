---
paths:
  - "**/*.sh"
---

# Rules for Shell Scripts

- A script starts with a comment: what it does, how to run it, what its exit
  codes mean.
- Git hooks and the hooks of the coding assistant are POSIX `sh`: they run in
  Git Bash on Windows and on any Linux. No bash-only syntax there (no arrays,
  no `[[ ]]`, no `pipefail`). A bash script starts with `set -euo pipefail`.
- Paths and values are passed as arguments and quoted (`"$path"`), never
  glued into a command string; file lists are passed with NUL separators
  (`-z`, `xargs -0`) when names may hold spaces.
- A hook never prints a secret value: only the file and the line.
- Temporary files go to `${TMPDIR:-/tmp}` and are removed at the end.
- Check the syntax with `sh -n <script>` after a change.
