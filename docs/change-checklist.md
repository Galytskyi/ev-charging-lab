# Change Checklist

Go through this list once, when a task is finished. While the work is in
progress, run only the tests of the part being changed; the build and all
tests run once, at the end of the task.

## 1. Code and tests in the same change

- Every behaviour change has a test in `tests/`.
- A new source or test file is added to its `CMakeLists.txt`.
- A route or body change also updates [api.md](api.md).
- A new error code is added to the error table of [api.md](api.md) with its
  HTTP status.
- A change of an interface, a file format or the data follows
  [versioning.md](versioning.md): a breaking change gets a new version of
  that part, and every change gets a line in `CHANGELOG.md`.

## 2. Build and tests

- The build has no errors and no warnings: MSVC `/W4 /WX`, GCC
  `-Wall -Wextra -Werror`.
- At the end of the task: a build without errors or warnings (from scratch
  only when the compiler or the preset changed), and `ctest` passes completely,
  with the new tests in its output.

### What a change needs

| Changed | Check |
|---|---|
| Documents (`*.md`) only | No build. `sh tools/check.sh`: links, encoding, forbidden words, `git diff --check` |
| C++ sources, tests, `CMakeLists.txt` | Build and `ctest` |
| `frontend/` only | No C++ build; the page is checked in the browser |
| `station/` or `docker/` | One station started and stopped on Windows; the image build on the Linux host, checked separately with the owner's permission |

## 3. Code rules

- The code follows [CODING_STYLE.md](CODING_STYLE.md).
- Comments explain the code on the spot and name no other document.
- Text and paths with characters outside ASCII are tested: Ukrainian,
  Russian and French letters and one character outside the Basic
  Multilingual Plane.
- No copyright lines, no author signatures, no mention of the tools used to
  write the code.

## 4. Live check

- The service starts, the smoke check of [build-and-run.md](build-and-run.md)
  passes.
- A change that touches stations: start one station, see it `available` on the
  page, stop it, see it leave the list.

## 5. Documents

- The nearest `README.md` and the documents of this folder match the change.

## 6. Commit

- The message follows the format of [CODING_STYLE.md](CODING_STYLE.md).
- `git status` shows only the intended files; no `.env`, no tokens.
- Commit and push only with the owner's permission.
