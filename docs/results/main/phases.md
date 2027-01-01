# Run of the tasks: phases

The tasks of [tasks.md](../../tasks/tasks.md) were carried out by agents of Claude Code:
the developers wrote the code, the tester checked it, the reviewer looked at the work at the checkpoints,
the orchestrator gave out the tasks and merged them.

From the journals of the agents and the events of the run. All the times are durations.

## Phase 1. Service skeleton

Length 1 h 33 min; 8 tasks and checkpoint K1.

| Task | Developer's work | Tokens, ≈ |
|---|---|---|
| 1.2 | 10 min | ≈537 k |
| 1.3 | 4 min | ≈119 k |
| 1.4 | 14 min | ≈705 k |
| 1.5 | 7 min | ≈396 k |
| 1.6 | 6 min | ≈238 k |
| 1.7 | 13 min | ≈790 k |
| 1.8 | 10 min | ≈520 k |
| 1.9 | 10 min | ≈369 k |

| Item | Time |
|---|---|
| Work of the developers, sum | 1 h 14 min |
| Work of the developers by the clock (two slots) | 1 h 01 min |
| Check of the whole phase by the tester | 9 min |
| Checkpoint K1 (review, fixes, check) | 19 min |
| Merge of the phase after the checkpoint | 1 min |
| Idle (nothing going on) | 4 min |
| Tokens of the phase, all agents and the orchestrator | ≈5.8 M |

## Phase 2. One station

Length 3 h 15 min; 7 tasks and checkpoint K2.

| Task | Developer's work | Tokens, ≈ |
|---|---|---|
| 2.2 | 5 min | ≈180 k |
| 2.3 | 24 min | ≈1.4 M |
| 2.4 | 23 min | ≈1.4 M |
| 2.5 | 23 min | ≈1.7 M |
| 2.6 | 23 min | ≈1.6 M |
| 2.7 | 25 min | ≈1.9 M |
| 2.8 | 23 min | ≈1.5 M |

| Item | Time |
|---|---|
| Work of the developers, sum | 2 h 25 min |
| Work of the developers by the clock (two slots) | 2 h 21 min |
| Check of the whole phase by the tester | 2 min |
| Checkpoint K2 (review, fixes, check) | 34 min |
| Merge of the phase after the checkpoint | 1 min |
| Idle (nothing going on) | 17 min |
| Tokens of the phase, all agents and the orchestrator | ≈13.3 M |

Between the end of the previous phase and the start of this one: 2 min.

## Phase 3. Station control

Length 2 h 00 min; 6 tasks and checkpoint K3.

| Task | Developer's work | Tokens, ≈ |
|---|---|---|
| 3.2 | 20 min | ≈1.3 M |
| 3.3 | 18 min | ≈1.3 M |
| 3.4 | 9 min | ≈386 k |
| 3.5 | 6 min | ≈294 k |
| 3.6 | 9 min | ≈381 k |
| 3.7 | 6 min | ≈221 k |

| Item | Time |
|---|---|
| Work of the developers, sum | 1 h 08 min |
| Work of the developers by the clock (two slots) | 1 h 02 min |
| Check of the whole phase by the tester | - |
| Checkpoint K3 (review, fixes, check) | 28 min |
| Merge of the phase after the checkpoint | 1 min |
| Idle (nothing going on) | 29 min |
| Tokens of the phase, all agents and the orchestrator | ≈7.8 M |

Between the end of the previous phase and the start of this one: 1 min.

## Phase 4. Station state

Length 1 h 23 min; 7 tasks and checkpoint K4.

| Task | Developer's work | Tokens, ≈ |
|---|---|---|
| 4.2 | 4 min | ≈147 k |
| 4.3 | 11 min | ≈669 k |
| 4.4 | 11 min | ≈434 k |
| 4.5 | 9 min | ≈408 k |
| 4.6 | 9 min | ≈583 k |
| 4.7 | 17 min | ≈792 k |
| 4.8 | 13 min | ≈752 k |

| Item | Time |
|---|---|
| Work of the developers, sum | 1 h 13 min |
| Work of the developers by the clock (two slots) | 47 min |
| Check of the whole phase by the tester | 9 min |
| Checkpoint K4 (review, fixes, check) | 24 min |
| Merge of the phase after the checkpoint | 1 min |
| Idle (nothing going on) | 3 min |
| Tokens of the phase, all agents and the orchestrator | ≈6.7 M |

Between the end of the previous phase and the start of this one: 1 min.

## Phase 5. MCP server

Length 1 h 17 min; 4 tasks and checkpoint K5.

| Task | Developer's work | Tokens, ≈ |
|---|---|---|
| 5.2 | 16 min | ≈1.1 M |
| 5.3 | 15 min | ≈993 k |
| 5.4 | 8 min | ≈492 k |
| 5.5 | 3 min | ≈97 k |

| Item | Time |
|---|---|
| Work of the developers, sum | 42 min |
| Work of the developers by the clock (two slots) | 42 min |
| Check of the whole phase by the tester | 8 min |
| Checkpoint K5 (review, fixes, check) | 23 min |
| Merge of the phase after the checkpoint | 1 min |
| Idle (nothing going on) | 3 min |
| Tokens of the phase, all agents and the orchestrator | ≈5.2 M |

Between the end of the previous phase and the start of this one: 1 min.

## Summary

| Phase | Tasks | Length | Finished |
|---|---|---|---|
| Phase 1. Service skeleton | 8 | 1 h 33 min | yes |
| Phase 2. One station | 7 | 3 h 15 min | yes |
| Phase 3. Station control | 6 | 2 h 00 min | yes |
| Phase 4. Station state | 7 | 1 h 23 min | yes |
| Phase 5. MCP server | 4 | 1 h 17 min | yes |

The whole run took 9 h 33 min; between the phases 5 min, idle inside the phases 55 min.

## What is not measured here

- The build, the tests and the writing of code inside the work of a developer: in
  [agents.md](agents.md), from the journals of the agents; here the work of a developer is the time
  from taking the task to handing it in.
- The work of the tester inside a checkpoint apart from the fixes: in [agents.md](agents.md).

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
