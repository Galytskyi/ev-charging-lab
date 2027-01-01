# Project Documentation

EV Charging Lab simulates a network of electric-vehicle charging stations.
Every station runs as a local process on Windows or as a container on Linux;
a C++ service starts and stops the
stations, follows their state and serves the web pages.

This directory documents decisions that apply to more than one part of the
repository. Instructions for a single folder live in the `README.md` of that
folder.

> **Status:** see [roadmap.md](roadmap.md), "Current Baseline". Where the
> code and a document disagree, the code wins and the document is corrected.

## Where to Start

1. [architecture.md](architecture.md) — components, module boundaries, the
   station lifecycle and the request paths.
2. [api.md](api.md) — the HTTP API: routes, request and response bodies,
   error format.
3. [station-simulator.md](station-simulator.md) — what a station container
   does, its states and how it talks to the service.
4. [security.md](security.md) — roles, access rules and the security
   controls.
5. [build-and-run.md](build-and-run.md) — build on Linux and Windows, start
   the service, smoke check.
6. [ui.md](ui.md) — the web interface: screens by role, the map, the
   developer console.
7. [roadmap.md](roadmap.md) — what is built now and what comes next.

## Working Rules

- [constitution.md](../.specify/memory/constitution.md) and
  [specs/](../specs/README.md) — the principles and the feature
  specifications of spec-driven development; kept for a later trial and not
  used now.
- [CODING_STYLE.md](CODING_STYLE.md) — how code, comments and commits are
  written.
- [versioning.md](versioning.md) — the version of the product, of its
  interfaces, files and data, and when each one grows.
- [change-checklist.md](change-checklist.md) — the steps a finished task goes
  through before its commit.
- [documentation-structure.md](documentation-structure.md) — the detailed map
  of the documents: what each file holds and when it is updated.
- [tasks/](tasks/plan.md) — the plan, the phases and the task cards the
  project was built from, in Russian.
- [results/main/](results/main/phases.md) — the results of the run: tasks, time and
  tokens.

## Update Rule

When a file changes its purpose, public contract or relation to other
components, update the nearest `README.md` in the same change. When a decision
affects several folders, also update [architecture.md](architecture.md) or
[api.md](api.md).
