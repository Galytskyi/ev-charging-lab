# General Rules

These rules hold for every file of this repository. The full rules are in
`docs/CODING_STYLE.md`; the files next to this one add what matters for one
kind of file.

- Everything here is in English: code, comments, documents, commit messages.
- The one exception is `docs/tasks/`, the plan, the phases and the task
  cards the project was built from: they stay
  in Russian, as they were written, and keep their task numbers.
- Development and every check run on Windows with Visual Studio 2019, where
  stations run as processes. A Linux host with containers is the deployment
  target; it is checked separately, with the owner's permission.
- A task ends with a build without errors or warnings and all tests passing;
  from scratch only when the compiler or the preset changed. While working, run
  only the tests of the part being changed; a single commit need not build
  on its own.
- Readability comes first. A reader who does not know the project, and is
  not an expert, understands each file from the file itself: what it does,
  where the data comes from and where it goes.
- Nothing refers to what can change or disappear: no document of planning,
  no section or item numbers, no task numbers in code or documents, no commit
  hashes.
- No copyright lines, no author signatures, no mention of the tools used to
  write the code.
- No machine-local details: no absolute local paths, drive letters, host
  addresses or names of one developer's machine. Paths are relative to the
  repository.
- Secrets never reach git: tokens and passwords come from environment
  variables. A fake value in a test carries the text "evc: not a secret".
- Text is never assumed to be ASCII: every text file is UTF-8 without a
  byte order mark, and text stays UTF-8 inside the program, in the API, the
  page, the logs and the database (`docs/CODING_STYLE.md`, Text and
  Encoding).
- Every interface, file format and data store has a version; the product
  version lives only in the root `CMakeLists.txt` (`docs/versioning.md`).
