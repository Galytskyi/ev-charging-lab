---
paths:
  - "**/*.md"
---

# Rules for Documents

- English, plain short sentences, for a reader who does not know the
  project.
- A document describes the behaviour as it is in the code or in a run, not
  from memory. Where a document and the code disagree, the document is fixed.
- Links point to files of this repository with relative paths; every link
  must lead to an existing file.
- No section or item numbers of other documents ("see 1.2"), no commit
  hashes, no planning documents, no names of other products.
- Diagrams are Mermaid.
- The behaviour of the product is described in `docs/` and kept in step
  with the code. Features are planned as phases and tasks; specifications
  in `specs/` are not used now.
- After a change run `git diff --check`.
