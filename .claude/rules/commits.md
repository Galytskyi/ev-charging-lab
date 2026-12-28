# Rules for Commits

The full rules are in `docs/CODING_STYLE.md`, section Commits.

```text
<What the commit does, in one short line>

<Description: what the commit changes, where, and why.>
```

- In English. The first line is short and says what the commit does:
  `Add the route GET /health`, `CI: build and test on Linux`.
- The description follows after an empty line when the first line is not
  enough. For a mechanical commit it holds the command, so the reviewer can
  repeat it.
- One action per commit; mechanical apart from manual; a move apart from a
  change; new first, then the switch, then the cleanup; about 200-300 changed
  lines at most. A single commit need not build on its own: the task ends
  with a build without errors or warnings and all tests passing.
- No hashes and no section numbers in the message. No author signatures and
  no `Co-Authored-By` lines.
- Never `--no-verify`.
