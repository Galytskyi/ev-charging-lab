# Constitution

The durable principles of this repository. Every feature specification
checks itself against them in its "Constitution check", and reviewers read
them. The code rules in detail are in [docs/CODING_STYLE.md](../../docs/CODING_STYLE.md);
the order of the checks before a commit is in
[docs/change-checklist.md](../../docs/change-checklist.md).

## Principles

### I. Behaviour is described from the code or a run

Every statement about what the service does MUST come from its code, its
tests or the output of a run; what was not verified MUST be said openly,
not filled in.

- Checked by: review of the change against the code and the test output.
- Rationale: a description that was not checked misleads the next reader
  more than a gap that is named.

### II. The contract matches the behaviour

The OpenAPI contract in `api/` and [docs/api.md](../../docs/api.md) MUST
change in the same commit as the route they describe and MUST match what the
service returns.

- Checked by: contract tests in `tests/` once the first route exists, and
  review.
- Rationale: the page and the MCP tools are built from the contract, so a
  contract that drifts from the code breaks them silently.

### III. A change of behaviour comes with its test

A change of behaviour in `src/` or `station/` MUST come with its test in
`tests/`, in the same change.

- Checked by: `ctest`, locally and in the pipeline.
- Rationale: a behaviour without a test can change unnoticed.

### IV. Modules depend one way

The modules MUST depend one way: `domain` ← `application` ← `http`,
`infrastructure` ← `composition`, as [src/README.md](../../src/README.md)
describes; `domain` MUST use only the C++ standard library. The web pages
MUST use only the documented API.

- Checked by: the module libraries in `src/*/CMakeLists.txt`, which link
  only what a module may see, and review.
- Rationale: one-way dependencies keep the station rules testable without a
  server, Docker or a database.

### V. C++17 without warnings, on Linux and Windows

The code MUST be C++17 and MUST build without warnings with GCC
(`-Wall -Wextra -Werror`) on Linux and with Visual Studio 2019
(`/W4 /WX`) on Windows. Linux code MUST NOT depend on one distribution.

- Checked by: the compiler flags in `CMakeLists.txt` and the builds on both
  platforms.
- Rationale: Linux is the main platform, Windows is kept working for
  development, and the hosts may run RHEL, Ubuntu or another system.

### VI. Code is written for people

Code, comments and commits MUST follow
[docs/CODING_STYLE.md](../../docs/CODING_STYLE.md): readability first, code
that is well documented, plain English, comments that explain on the spot and
refer to no document, section or task number and no commit hash, no copyright
lines, no author signatures, no mention of the tools used to write the code.
Every commit MUST be easy to review: one action, mechanical apart from manual,
a move apart from a change, small.

- Checked by: review against the coding style.
- Rationale: the next reader, who may not know the project, must understand a
  file from the file itself and a commit from the commit itself.

### VII. One way in: the page and MCP reach the same use cases

Every MCP tool MUST map to an HTTP route and run through the same router and
the same checks. An operation MUST NOT exist only for MCP or only for the
page.

- Checked by: review of `composition` and the MCP tool table in
  [docs/api.md](../../docs/api.md).
- Rationale: one path means one set of checks and one behaviour to test.

### VIII. The host stays clean

Everything the project puts on a host MUST live in one folder and carry the
label `ev-charging=1`, so it is removed completely in one step. The project
MUST work with Docker and with Podman.

- Checked by: the deployment scripts in `deploy/` and a removal run on the
  target host.
- Rationale: the hosts are shared; an experiment must not leave traces.

### IX. Secrets stay out of git and logs

Tokens and keys MUST come from the environment or from files readable only
by their owner; they MUST NOT reach git, logs or error replies.

- Checked by: the pre-commit hook in `tools/git-hooks/` and review.
- Rationale: a secret in git or in a log stays readable after it is removed.

### X. Text in every language stays whole

Text MUST be UTF-8 everywhere: in files, inside the program, in the API, on
the page, in the logs and in the database. Text that people read
(addresses, messages, display names, translations) MUST keep every
character of every language the interface speaks; text MUST NOT be assumed
to be ASCII. Identifiers that become names of containers, processes or
files MAY be ASCII, and then say so.

- Checked by: tests with Ukrainian, Russian and French letters and one
  character outside the Basic Multilingual Plane, and review.
- Rationale: text garbled or cut at one boundary breaks the service for
  every user of that language.

## Governance

A principle is added, changed or removed in a change of its own, with the
reason in the commit message. The version below follows the change: a new or
removed principle raises the minor number, a wording fix the patch number.

**Version**: 1.1.0
