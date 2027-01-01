# Run of the tasks: time of the agents

The tasks of [tasks.md](../../tasks/tasks.md) were carried out by agents of Claude Code:
the developers wrote the code, the tester checked it, the reviewer looked at the work at the checkpoints,
the orchestrator gave out the tasks and merged them.

From the journals of the agents. Every gap between two entries of a journal is given to what ended it:

- **model thinking and writing**: from the answer of a command to the next step of the model;
- **build and tests**: the build and test commands of the product, and waiting for
  them in a loop of `sleep`; the build and the tests almost always go in one command, so in one column;
- **mechanical checks**: `tools/check.sh` and the scripted checks of a build and of a phase (not the
  review: the review is the row "reviewer");
- **other commands**: reading files, edits, git, running the product;
- **waiting**: while a task in the background went on and the agent did nothing.

The columns add up to "Total". All the time in hours and minutes (h:min), roughly; `<0:01` is less than
a minute. The rows of "By agent" go in the order the agents started. The length of each phase is in
[phases.md](phases.md), the tokens by kind in [tokens.md](tokens.md).

## By phase

| Phase | Who | Total | Model thinking and writing | Build and tests | Mechanical checks | Other commands: reading, edits, git, running the service | Waiting for background tasks | Tokens, ≈ |
|---|---|---|---|---|---|---|---|---|
| 1 | developers | 1:15 | 0:57 | 0:03 | 0:01 | 0:14 | 0:01 | ≈4.0 M |
| 1 | tester | 0:11 | 0:02 | 0:04 | <0:01 | 0:05 | <0:01 | ≈224 k |
| 1 | reviewer | 0:07 | 0:05 | <0:01 | <0:01 | 0:02 | <0:01 | ≈535 k |
| 1 | code search | 0:01 | 0:01 | <0:01 | 0:00 | <0:01 | <0:01 | ≈60 k |
| 1 | card check | 0:01 | 0:01 | 0:00 | 0:00 | <0:01 | <0:01 | ≈110 k |
| 1 | orchestrator | — | — | — | — | — | — | ≈897 k |
| 1 | **whole phase** | — | — | — | — | — | — | **≈5.8 M** |
| 2 | developers | 2:32 | 1:58 | 0:09 | <0:01 | 0:24 | 0:01 | ≈10.3 M |
| 2 | tester | 0:18 | 0:02 | 0:11 | <0:01 | 0:04 | <0:01 | ≈286 k |
| 2 | reviewer | 0:11 | 0:07 | <0:01 | 0:00 | 0:04 | <0:01 | ≈907 k |
| 2 | code search | 0:01 | 0:01 | <0:01 | 0:00 | <0:01 | <0:01 | ≈65 k |
| 2 | card check | 0:02 | 0:02 | 0:00 | 0:00 | <0:01 | <0:01 | ≈215 k |
| 2 | orchestrator | — | — | — | — | — | — | ≈1.5 M |
| 2 | **whole phase** | — | — | — | — | — | — | **≈13.3 M** |
| 3 | developers | 1:12 | 0:51 | 0:04 | 0:01 | 0:16 | 0:01 | ≈4.6 M |
| 3 | tester | 0:24 | 0:03 | 0:14 | <0:01 | 0:07 | <0:01 | ≈414 k |
| 3 | reviewer | 0:08 | 0:05 | <0:01 | 0:00 | 0:02 | <0:01 | ≈656 k |
| 3 | code search | 0:01 | 0:01 | <0:01 | 0:00 | <0:01 | <0:01 | ≈71 k |
| 3 | card check | 0:01 | 0:01 | 0:00 | 0:00 | <0:01 | <0:01 | ≈154 k |
| 3 | orchestrator | — | — | — | — | — | — | ≈1.9 M |
| 3 | **whole phase** | — | — | — | — | — | — | **≈7.8 M** |
| 4 | developers | 1:09 | 0:49 | 0:02 | <0:01 | 0:17 | 0:01 | ≈4.0 M |
| 4 | tester | 0:15 | 0:02 | 0:06 | 0:03 | 0:05 | <0:01 | ≈230 k |
| 4 | reviewer | 0:09 | 0:06 | <0:01 | <0:01 | 0:03 | <0:01 | ≈668 k |
| 4 | code search | 0:01 | 0:01 | 0:00 | 0:00 | <0:01 | <0:01 | ≈108 k |
| 4 | card check | 0:01 | 0:01 | 0:00 | 0:00 | <0:01 | <0:01 | ≈132 k |
| 4 | orchestrator | — | — | — | — | — | — | ≈1.5 M |
| 4 | **whole phase** | — | — | — | — | — | — | **≈6.7 M** |
| 5 | developers | 0:45 | 0:33 | 0:02 | 0:00 | 0:10 | <0:01 | ≈2.9 M |
| 5 | tester | 0:15 | 0:01 | 0:11 | 0:00 | 0:03 | <0:01 | ≈189 k |
| 5 | reviewer | 0:08 | 0:05 | <0:01 | 0:00 | 0:02 | <0:01 | ≈562 k |
| 5 | card check | 0:01 | 0:01 | 0:00 | 0:00 | <0:01 | <0:01 | ≈92 k |
| 5 | orchestrator | — | — | — | — | — | — | ≈1.4 M |
| 5 | **whole phase** | — | — | — | — | — | — | **≈5.2 M** |

## By agent

| Agent | Task | Total | Model thinking and writing | Build and tests | Mechanical checks | Other commands: reading, edits, git, running the service | Waiting for background tasks | Tokens, ≈ |
|---|---|---|---|---|---|---|---|---|
| developer | 1.2 | 0:09 | 0:07 | <0:01 | 0:00 | 0:03 | <0:01 | ≈537 k |
| card check | phase 1 | 0:01 | 0:01 | 0:00 | 0:00 | <0:01 | <0:01 | ≈110 k |
| developer | 1.3 | 0:03 | 0:02 | <0:01 | 0:00 | 0:01 | <0:01 | ≈119 k |
| developer | 1.4 | 0:14 | 0:12 | 0:00 | 0:01 | 0:01 | <0:01 | ≈705 k |
| code search | 1.5 | 0:01 | 0:01 | <0:01 | 0:00 | <0:01 | <0:01 | ≈60 k |
| developer | 1.5 | 0:06 | 0:05 | 0:01 | 0:00 | 0:01 | <0:01 | ≈336 k |
| developer | 1.6 | 0:05 | 0:04 | 0:01 | 0:00 | 0:01 | <0:01 | ≈238 k |
| developer | 1.7 | 0:13 | 0:10 | <0:01 | 0:00 | 0:02 | <0:01 | ≈790 k |
| developer | 1.8 | 0:09 | 0:07 | <0:01 | 0:00 | 0:02 | <0:01 | ≈520 k |
| developer | 1.9 | 0:09 | 0:07 | 0:00 | <0:01 | 0:02 | <0:01 | ≈369 k |
| tester | phase 1 | 0:08 | 0:01 | 0:02 | <0:01 | 0:04 | <0:01 | ≈167 k |
| reviewer | K1 | 0:07 | 0:05 | <0:01 | <0:01 | 0:02 | <0:01 | ≈535 k |
| card check | phase 2 | 0:02 | 0:02 | 0:00 | 0:00 | <0:01 | <0:01 | ≈215 k |
| developer | K1 | 0:07 | 0:04 | 0:01 | 0:00 | 0:02 | <0:01 | ≈378 k |
| tester | K1 | 0:03 | <0:01 | 0:02 | 0:00 | 0:01 | <0:01 | ≈57 k |
| developer | 2.2 | 0:04 | 0:03 | 0:00 | <0:01 | 0:01 | <0:01 | ≈180 k |
| developer | 2.3 | 0:21 | 0:17 | 0:01 | <0:01 | 0:03 | <0:01 | ≈1.3 M |
| code search | 2.4 | 0:01 | 0:01 | <0:01 | 0:00 | <0:01 | <0:01 | ≈65 k |
| developer | 2.4 | 0:22 | 0:18 | 0:01 | 0:00 | 0:03 | <0:01 | ≈1.3 M |
| developer | 2.5 | 0:23 | 0:17 | 0:02 | 0:00 | 0:03 | <0:01 | ≈1.7 M |
| developer | 2.6 | 0:22 | 0:17 | 0:01 | 0:00 | 0:04 | <0:01 | ≈1.6 M |
| developer | 2.7 | 0:25 | 0:19 | 0:02 | 0:00 | 0:04 | <0:01 | ≈1.9 M |
| developer | 2.8 | 0:22 | 0:18 | 0:01 | 0:00 | 0:03 | <0:01 | ≈1.5 M |
| tester | phase 2 | 0:07 | 0:01 | 0:05 | 0:00 | 0:01 | <0:01 | ≈138 k |
| developer | 2.3 | 0:01 | <0:01 | 0:00 | 0:00 | <0:01 | <0:01 | ≈57 k |
| tester | phase 2 | 0:02 | <0:01 | 0:01 | 0:00 | <0:01 | <0:01 | ≈34 k |
| reviewer | K2 | 0:11 | 0:07 | <0:01 | 0:00 | 0:04 | <0:01 | ≈907 k |
| card check | phase 3 | 0:01 | 0:01 | 0:00 | 0:00 | <0:01 | <0:01 | ≈154 k |
| developer | K2 | 0:12 | 0:08 | 0:01 | 0:00 | 0:03 | <0:01 | ≈791 k |
| tester | K2 | 0:09 | 0:01 | 0:05 | <0:01 | 0:03 | <0:01 | ≈114 k |
| developer | 3.2 | 0:17 | 0:11 | 0:02 | 0:00 | 0:03 | <0:01 | ≈1.2 M |
| code search | 3.4 | 0:01 | 0:01 | <0:01 | 0:00 | <0:01 | <0:01 | ≈71 k |
| developer | 3.3 | 0:18 | 0:13 | 0:01 | 0:00 | 0:03 | <0:01 | ≈1.3 M |
| developer | 3.4 | 0:06 | 0:04 | 0:00 | 0:00 | 0:02 | <0:01 | ≈279 k |
| developer | 3.7 | 0:05 | 0:04 | 0:00 | <0:01 | 0:01 | <0:01 | ≈221 k |
| developer | 3.4 | 0:01 | <0:01 | 0:00 | 0:00 | <0:01 | <0:01 | ≈36 k |
| developer | 3.5 | 0:05 | 0:04 | 0:00 | 0:00 | 0:01 | <0:01 | ≈294 k |
| developer | 3.6 | 0:06 | 0:04 | <0:01 | <0:01 | 0:02 | <0:01 | ≈331 k |
| tester | phase 3 | 0:12 | 0:02 | 0:06 | 0:00 | 0:03 | <0:01 | ≈199 k |
| developer | 3.2 | 0:02 | 0:01 | <0:01 | 0:00 | <0:01 | <0:01 | ≈79 k |
| tester | phase 3 | 0:03 | <0:01 | 0:02 | 0:00 | <0:01 | <0:01 | ≈48 k |
| developer | 3.6 | 0:02 | 0:01 | 0:00 | 0:01 | <0:01 | <0:01 | ≈50 k |
| tester | phase 3 | 0:03 | <0:01 | 0:02 | <0:01 | 0:01 | <0:01 | ≈47 k |
| reviewer | K3 | 0:08 | 0:05 | <0:01 | 0:00 | 0:02 | <0:01 | ≈656 k |
| card check | phase 4 | 0:01 | 0:01 | 0:00 | 0:00 | <0:01 | <0:01 | ≈132 k |
| developer | K3 | 0:11 | 0:08 | <0:01 | 0:00 | 0:03 | <0:01 | ≈741 k |
| tester | K3 | 0:08 | 0:01 | 0:04 | 0:00 | 0:02 | <0:01 | ≈120 k |
| developer | 4.2 | 0:03 | 0:02 | 0:00 | 0:00 | 0:01 | <0:01 | ≈147 k |
| developer | 4.3 | 0:11 | 0:07 | 0:01 | 0:00 | 0:02 | <0:01 | ≈669 k |
| developer | 4.4 | 0:07 | 0:05 | 0:00 | 0:00 | 0:02 | <0:01 | ≈396 k |
| developer | 4.4 | 0:01 | <0:01 | 0:00 | 0:00 | <0:01 | <0:01 | ≈39 k |
| developer | 4.7 | 0:12 | 0:08 | 0:01 | 0:00 | 0:04 | <0:01 | ≈736 k |
| developer | 4.5 | 0:08 | 0:06 | 0:00 | 0:00 | 0:02 | <0:01 | ≈408 k |
| code search | 4.6 | 0:01 | 0:01 | 0:00 | 0:00 | <0:01 | <0:01 | ≈108 k |
| developer | 4.6 | 0:07 | 0:06 | 0:00 | 0:00 | 0:01 | <0:01 | ≈440 k |
| developer | 4.7 | 0:01 | 0:01 | 0:00 | 0:00 | 0:01 | <0:01 | ≈55 k |
| developer | 4.6 | 0:01 | <0:01 | 0:00 | 0:00 | <0:01 | <0:01 | ≈35 k |
| developer | 4.8 | 0:13 | 0:10 | <0:01 | <0:01 | 0:02 | <0:01 | ≈752 k |
| tester | phase 4 | 0:08 | 0:01 | 0:01 | 0:03 | 0:03 | <0:01 | ≈155 k |
| reviewer | K4 | 0:09 | 0:06 | <0:01 | <0:01 | 0:03 | <0:01 | ≈668 k |
| card check | phase 5 | 0:01 | 0:01 | 0:00 | 0:00 | <0:01 | <0:01 | ≈92 k |
| developer | K4 | 0:05 | 0:03 | 0:00 | 0:00 | 0:02 | <0:01 | ≈293 k |
| tester | K4 | 0:07 | 0:01 | 0:04 | 0:00 | 0:02 | <0:01 | ≈76 k |
| developer | 5.2 | 0:16 | 0:12 | 0:01 | 0:00 | 0:03 | <0:01 | ≈1.1 M |
| developer | 5.3 | 0:15 | 0:11 | 0:01 | 0:00 | 0:03 | <0:01 | ≈993 k |
| developer | 5.4 | 0:08 | 0:06 | 0:01 | 0:00 | 0:01 | <0:01 | ≈492 k |
| developer | 5.5 | 0:02 | 0:01 | 0:00 | 0:00 | 0:01 | <0:01 | ≈97 k |
| tester | phase 5 | 0:07 | 0:01 | 0:05 | 0:00 | 0:01 | <0:01 | ≈103 k |
| reviewer | K5 | 0:08 | 0:05 | <0:01 | 0:00 | 0:02 | <0:01 | ≈562 k |
| developer | K5 | 0:05 | 0:03 | <0:01 | 0:00 | 0:02 | <0:01 | ≈288 k |
| tester | K5 | 0:08 | 0:01 | 0:06 | 0:00 | 0:01 | <0:01 | ≈86 k |

| Agent | Total | Model thinking and writing | Build and tests | Mechanical checks | Other commands: reading, edits, git, running the service | Waiting for background tasks | Tokens, ≈ |
|---|---|---|---|---|---|---|---|
| developers | 6:54 | 5:08 | 0:19 | 0:02 | 1:21 | 0:03 | ≈25.8 M |
| tester | 1:24 | 0:10 | 0:47 | 0:04 | 0:23 | 0:01 | ≈1.3 M |
| reviewer | 0:42 | 0:28 | <0:01 | <0:01 | 0:13 | <0:01 | ≈3.3 M |
| code search | 0:05 | 0:03 | <0:01 | 0:00 | 0:01 | <0:01 | ≈305 k |
| card check | 0:06 | 0:06 | 0:00 | 0:00 | <0:01 | <0:01 | ≈704 k |
| orchestrator | — | — | — | — | — | — | ≈7.3 M |
| **Total** | 9:11 | 5:55 | 1:06 | 0:06 | 1:59 | 0:05 | ≈38.8 M |

## How the tokens are counted

"Tokens, ≈" is one number for an agent, a task or a phase: all the tokens of the journals of Claude Code
as plain input. Each kind of token is multiplied by its weight: how many times it costs more or less than
plain input:

| Kind | Weight |
|---|---|
| written by the model | ×5 |
| written to the cache | ×1.25 |
| new input | ×1 |
| read from the cache | ×0.05 |

For example, task 1.2: 47 k×5 + 111 k×1.25 + <1 k + 3.2 M×0.05 = ≈537 k tokens.

A task: the agents made for it (its developer, the code search for it, its tester in the mode "task").
A phase: all its agents (the tasks, the tester of the phase, the checkpoint) and the orchestrator while it
went on. Agents of another model are counted with the same weights.
