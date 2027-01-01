# Feature Specifications

Each folder here describes one feature that changes behaviour: what it does,
why, what is in and out, how it behaves from the outside and when it is done.
A spec holds no steps of work.

Specifications are not part of the current way of work: features are planned
as phases and tasks, and the behaviour of the product is described in `docs/`.
This folder is kept for a later, separate trial of spec-driven development.

## Folder of a Feature

```text
specs/NNN-short-name/
+-- spec.md        what the feature does and why; requirements FR-001 ...;
|                  "Done when" SC-001 ...; decisions; constitution check
+-- contracts/     request and response bodies, only when they grow long
```

The name is a sequence number and a short name. Numbers are never reused, so
a removed folder leaves a gap.

## How a Spec Is Written

The skill [spec](../.claude/skills/spec/SKILL.md) writes a spec: say "write
the spec for ..." in a conversation opened in this repository. It reads the
constitution and the documents of the area, asks about everything that is not
clear, and writes `spec.md` with a fixed layout. A small feature gets a short
spec: why, requirements, out of scope, done when.

The rules every feature follows are in
[the constitution](../.specify/memory/constitution.md).

## Features

| Folder | Feature | Status |
|---|---|---|
| — | No feature yet | — |
