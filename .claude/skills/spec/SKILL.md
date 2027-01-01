---
name: spec
description: Write the specification of one feature of EV Charging Lab in specs/NNN-name/spec.md - what the feature does, why, what is in and out, how it behaves from the outside and when it is done. Use when the owner asks to describe or specify a feature ("write the spec for ...", "describe the feature ..."). Only for a feature that changes behaviour (the service answers something, a station sends something); not for docs, tooling or small fixes.
---

# Spec: describe one feature

A spec says **what** a feature does and **why**, as seen from the outside:
requests and answers, messages, pages, settings, exit codes. It does not say
how the code is built, and it holds no steps of work. The work itself is
planned as phases and tasks and only points to this file.

## 1. Read first

1. [The constitution](../../../.specify/memory/constitution.md): every
   principle the feature must keep.
2. [specs/README.md](../../../specs/README.md): the list of features and the
   numbers already taken.
3. The documents of the area the feature touches, in `docs/` (for example
   `architecture.md`, `api.md`, `station-simulator.md`, `ui.md`), and the
   code it touches, if there is code. A fact about the current behaviour is
   taken from the code or from a run, never from memory.

## 2. Ask before writing

Collect what is not clear: a value, a limit, an error case, a choice between
two behaviours. Ask the owner about each one in a short list. Never invent an
answer. What stays open after the answers goes into "Open decisions".

## 3. Name the folder

`specs/NNN-short-name/spec.md`:

- `NNN` is the next free number with three digits: 001, 002 ... A number is
  never reused, even when a folder is removed.
- `short-name` is two or three English words in lower case with hyphens:
  `service-skeleton`, `station-boot`.

## 4. Write the spec

In English, in plain short sentences, for a reader who does not know the
project. Use this layout. A section with nothing to say is left out.

```markdown
# <Feature name>

## Why

One or two sentences: what problem the feature solves and for whom
(administrator, operator, driver, developer).

## Scope

In scope:
- ...

Out of scope:
- ... (with the reason, if it is not obvious)

## Scenarios

### <Scenario name> (priority P1)

Why this priority: ...

- Given ..., when ..., then ...
- Given ..., when ..., then ...

## Requirements

- FR-001: The service MUST ...
- FR-002: ...

## Edge cases

- What happens when ...

## Done when

- SC-001: <an observable result and the command that shows it>,
  for example: `curl -s http://localhost:8080/health` prints
  `{"status":"ok"}`.

## Decisions

| Decision | Reason |
|---|---|
| ... | ... |

## Open decisions

- ...

## Constitution check

- I. <principle name>: how the feature keeps it.
- ...
```

For a small feature, Why, Requirements, Out of scope and Done when are
enough.

## 5. Rules

- Every requirement and every "Done when" item can be checked by a request, a
  command or a test. A wish ("fast", "convenient") is not a requirement.
- Behaviour only: no class names, no file layout, no steps of work.
- Contracts (request and response bodies) that grow long go to
  `specs/NNN-short-name/contracts/` and the spec links to them.
- The text refers to nothing that can change or disappear: no plan documents,
  no task or section numbers, no commit hashes. Links inside this repository
  (`docs/`, `specs/`, the constitution) are allowed.
- No copyright lines, no author signatures, no mention of the tools used to
  write it.
- Where the spec disagrees with the code later, the spec is fixed to match the
  code and the tests.

## 6. Finish

1. Add the feature to the table "Features" in `specs/README.md` with the
   status `draft`.
2. Run `git diff --check`.
3. Tell the owner the path of the new file, the list of open decisions, and
   that nothing is committed. Commit only on the owner's word.
