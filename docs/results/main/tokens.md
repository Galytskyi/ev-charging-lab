# Run of the tasks: tokens

The tasks of [tasks.md](../../tasks/tasks.md) were carried out by agents of Claude Code:
the developers wrote the code, the tester checked it, the reviewer looked at the work at the checkpoints,
the orchestrator gave out the tasks and merged them.

From the journals of Claude Code: every answer of the model records how many tokens it took. "Read from
the cache" is the whole conversation that the model reads again at each step; it costs less than new
input. The orchestrator is the main conversation, all its sessions; it is split by phase at the start of
each phase. The rows of "By task" go in the order the agents started. The time of the agents is in
[agents.md](agents.md) next to this file.

## By phase

| Phase | Who | Tokens, ≈ | Total | Written by the model | New input | Written to the cache | Read from the cache |
|---|---|---|---|---|---|---|---|
| before the first phase | orchestrator | ≈18 k | 177 k | 1 k | <1 k | 3 k | 173 k |
| 1 | developers | ≈4.0 M | 24.2 M | 376 k | <1 k | 765 k | 23.1 M |
| 1 | tester | ≈224 k | 1.1 M | 14 k | <1 k | 82 k | 1.0 M |
| 1 | reviewer | ≈535 k | 4.1 M | 26 k | <1 k | 170 k | 3.9 M |
| 1 | code search | ≈60 k | 135 k | 5 k | <1 k | 24 k | 106 k |
| 1 | card check | ≈110 k | 238 k | 8 k | <1 k | 47 k | 183 k |
| 1 | orchestrator | ≈897 k | 10.5 M | 51 k | <1 k | 99 k | 10.3 M |
| 2 | developers | ≈10.3 M | 90.6 M | 803 k | 1 k | 1.5 M | 88.2 M |
| 2 | tester | ≈286 k | 1.4 M | 15 k | <1 k | 116 k | 1.3 M |
| 2 | reviewer | ≈907 k | 9.4 M | 36 k | <1 k | 214 k | 9.2 M |
| 2 | code search | ≈65 k | 129 k | 5 k | <1 k | 28 k | 97 k |
| 2 | card check | ≈215 k | 780 k | 17 k | <1 k | 77 k | 686 k |
| 2 | orchestrator | ≈1.5 M | 22.5 M | 55 k | <1 k | 96 k | 22.3 M |
| 3 | developers | ≈4.6 M | 37.8 M | 331 k | <1 k | 872 k | 36.6 M |
| 3 | tester | ≈414 k | 2.2 M | 27 k | <1 k | 144 k | 2.0 M |
| 3 | reviewer | ≈656 k | 5.9 M | 28 k | <1 k | 184 k | 5.7 M |
| 3 | code search | ≈71 k | 200 k | 4 k | <1 k | 34 k | 162 k |
| 3 | card check | ≈154 k | 415 k | 10 k | <1 k | 69 k | 335 k |
| 3 | orchestrator | ≈1.9 M | 30.5 M | 53 k | <1 k | 97 k | 30.4 M |
| 4 | developers | ≈4.0 M | 26.5 M | 327 k | <1 k | 852 k | 25.3 M |
| 4 | tester | ≈230 k | 1.3 M | 14 k | <1 k | 81 k | 1.2 M |
| 4 | reviewer | ≈668 k | 5.2 M | 34 k | <1 k | 199 k | 5.0 M |
| 4 | code search | ≈108 k | 373 k | 6 k | <1 k | 51 k | 316 k |
| 4 | card check | ≈132 k | 320 k | 10 k | <1 k | 55 k | 255 k |
| 4 | orchestrator | ≈1.5 M | 14.1 M | 52 k | <1 k | 483 k | 13.6 M |
| 5 | developers | ≈2.9 M | 23.5 M | 221 k | <1 k | 562 k | 22.8 M |
| 5 | tester | ≈189 k | 881 k | 12 k | <1 k | 71 k | 798 k |
| 5 | reviewer | ≈562 k | 4.9 M | 30 k | <1 k | 141 k | 4.7 M |
| 5 | card check | ≈92 k | 215 k | 6 k | <1 k | 42 k | 166 k |
| 5 | orchestrator | ≈1.4 M | 10.4 M | 31 k | <1 k | 589 k | 9.8 M |

| Phase | Tokens, ≈ | Total | Written by the model | New input | Written to the cache | Read from the cache |
|---|---|---|---|---|---|---|
| before the first phase | ≈18 k | 177 k | 1 k | <1 k | 3 k | 173 k |
| 1 | ≈5.8 M | 40.3 M | 480 k | 1 k | 1.2 M | 38.6 M |
| 2 | ≈13.3 M | 124.8 M | 931 k | 2 k | 2.1 M | 121.8 M |
| 3 | ≈7.8 M | 77.1 M | 453 k | 1 k | 1.4 M | 75.2 M |
| 4 | ≈6.7 M | 47.8 M | 443 k | 1 k | 1.7 M | 45.7 M |
| 5 | ≈5.2 M | 39.9 M | 301 k | <1 k | 1.4 M | 38.2 M |

## By agent

| Agent | Tokens, ≈ | Total | Written by the model | New input | Written to the cache | Read from the cache |
|---|---|---|---|---|---|---|
| developers | ≈25.8 M | 202.7 M | 2.1 M | 4 k | 4.6 M | 196.1 M |
| tester | ≈1.3 M | 6.9 M | 82 k | <1 k | 494 k | 6.3 M |
| reviewer | ≈3.3 M | 29.5 M | 154 k | <1 k | 908 k | 28.4 M |
| code search | ≈305 k | 838 k | 20 k | <1 k | 138 k | 681 k |
| card check | ≈704 k | 2.0 M | 52 k | <1 k | 291 k | 1.6 M |
| orchestrator | ≈7.3 M | 88.2 M | 243 k | <1 k | 1.4 M | 86.5 M |
| **Total** | ≈38.8 M | 330.1 M | 2.6 M | 6 k | 7.8 M | 319.7 M |

## By task

| Agent | Task | Tokens, ≈ | Total | Written by the model | New input | Written to the cache | Read from the cache |
|---|---|---|---|---|---|---|---|
| developer | 1.2 | ≈537 k | 3.4 M | 47 k | <1 k | 111 k | 3.2 M |
| card check | phase 1 | ≈110 k | 238 k | 8 k | <1 k | 47 k | 183 k |
| developer | 1.3 | ≈119 k | 525 k | 12 k | <1 k | 29 k | 484 k |
| developer | 1.4 | ≈705 k | 3.7 M | 76 k | <1 k | 121 k | 3.5 M |
| code search | 1.5 | ≈60 k | 135 k | 5 k | <1 k | 24 k | 106 k |
| developer | 1.5 | ≈336 k | 1.6 M | 36 k | <1 k | 65 k | 1.5 M |
| developer | 1.6 | ≈238 k | 1.1 M | 24 k | <1 k | 52 k | 1.0 M |
| developer | 1.7 | ≈790 k | 6.4 M | 65 k | <1 k | 126 k | 6.2 M |
| developer | 1.8 | ≈520 k | 3.5 M | 46 k | <1 k | 96 k | 3.4 M |
| developer | 1.9 | ≈369 k | 1.4 M | 44 k | <1 k | 70 k | 1.2 M |
| tester | phase 1 | ≈167 k | 918 k | 11 k | <1 k | 57 k | 850 k |
| reviewer | K1 | ≈535 k | 4.1 M | 26 k | <1 k | 170 k | 3.9 M |
| card check | phase 2 | ≈215 k | 780 k | 17 k | <1 k | 77 k | 686 k |
| developer | K1 | ≈378 k | 2.7 M | 26 k | <1 k | 95 k | 2.6 M |
| tester | K1 | ≈57 k | 211 k | 3 k | <1 k | 25 k | 182 k |
| developer | 2.2 | ≈180 k | 650 k | 19 k | <1 k | 46 k | 585 k |
| developer | 2.3 | ≈1.3 M | 9.7 M | 117 k | <1 k | 209 k | 9.4 M |
| code search | 2.4 | ≈65 k | 129 k | 5 k | <1 k | 28 k | 97 k |
| developer | 2.4 | ≈1.3 M | 9.5 M | 129 k | <1 k | 188 k | 9.2 M |
| developer | 2.5 | ≈1.7 M | 15.5 M | 120 k | <1 k | 238 k | 15.2 M |
| developer | 2.6 | ≈1.6 M | 15.5 M | 116 k | <1 k | 238 k | 15.2 M |
| developer | 2.7 | ≈1.9 M | 19.3 M | 126 k | <1 k | 240 k | 19.0 M |
| developer | 2.8 | ≈1.5 M | 12.9 M | 121 k | <1 k | 207 k | 12.6 M |
| tester | phase 2 | ≈138 k | 775 k | 7 k | <1 k | 54 k | 713 k |
| developer | 2.3 | ≈57 k | 194 k | 3 k | <1 k | 28 k | 163 k |
| tester | phase 2 | ≈34 k | 71 k | 2 k | <1 k | 19 k | 50 k |
| reviewer | K2 | ≈907 k | 9.4 M | 36 k | <1 k | 214 k | 9.2 M |
| card check | phase 3 | ≈154 k | 415 k | 10 k | <1 k | 69 k | 335 k |
| developer | K2 | ≈791 k | 7.3 M | 52 k | <1 k | 139 k | 7.1 M |
| tester | K2 | ≈114 k | 585 k | 7 k | <1 k | 43 k | 536 k |
| developer | 3.2 | ≈1.2 M | 12.3 M | 74 k | <1 k | 189 k | 12.1 M |
| code search | 3.4 | ≈71 k | 200 k | 4 k | <1 k | 34 k | 162 k |
| developer | 3.3 | ≈1.3 M | 12.7 M | 89 k | <1 k | 218 k | 12.4 M |
| developer | 3.4 | ≈279 k | 1.2 M | 30 k | <1 k | 57 k | 1.1 M |
| developer | 3.7 | ≈221 k | 838 k | 23 k | <1 k | 54 k | 761 k |
| developer | 3.4 | ≈36 k | 142 k | 2 k | <1 k | 14 k | 125 k |
| developer | 3.5 | ≈294 k | 1.3 M | 28 k | <1 k | 75 k | 1.2 M |
| developer | 3.6 | ≈331 k | 2.3 M | 27 k | <1 k | 70 k | 2.2 M |
| tester | phase 3 | ≈199 k | 1.2 M | 13 k | <1 k | 61 k | 1.1 M |
| developer | 3.2 | ≈79 k | 322 k | 5 k | <1 k | 31 k | 286 k |
| tester | phase 3 | ≈48 k | 135 k | 3 k | <1 k | 22 k | 110 k |
| developer | 3.6 | ≈50 k | 165 k | 3 k | <1 k | 21 k | 141 k |
| tester | phase 3 | ≈47 k | 214 k | 3 k | <1 k | 18 k | 193 k |
| reviewer | K3 | ≈656 k | 5.9 M | 28 k | <1 k | 184 k | 5.7 M |
| card check | phase 4 | ≈132 k | 320 k | 10 k | <1 k | 55 k | 255 k |
| developer | K3 | ≈741 k | 6.6 M | 49 k | <1 k | 143 k | 6.4 M |
| tester | K3 | ≈120 k | 593 k | 8 k | <1 k | 44 k | 542 k |
| developer | 4.2 | ≈147 k | 436 k | 14 k | <1 k | 46 k | 376 k |
| developer | 4.3 | ≈669 k | 5.4 M | 49 k | <1 k | 132 k | 5.2 M |
| developer | 4.4 | ≈396 k | 2.2 M | 35 k | <1 k | 94 k | 2.0 M |
| developer | 4.4 | ≈39 k | 152 k | 3 k | <1 k | 14 k | 135 k |
| developer | 4.7 | ≈736 k | 5.9 M | 56 k | <1 k | 134 k | 5.7 M |
| developer | 4.5 | ≈408 k | 2.1 M | 39 k | <1 k | 88 k | 2.0 M |
| code search | 4.6 | ≈108 k | 373 k | 6 k | <1 k | 51 k | 316 k |
| developer | 4.6 | ≈440 k | 2.6 M | 37 k | <1 k | 103 k | 2.5 M |
| developer | 4.7 | ≈55 k | 246 k | 4 k | <1 k | 20 k | 222 k |
| developer | 4.6 | ≈35 k | 132 k | 2 k | <1 k | 14 k | 116 k |
| developer | 4.8 | ≈752 k | 5.2 M | 67 k | <1 k | 133 k | 5.0 M |
| tester | phase 4 | ≈155 k | 944 k | 9 k | <1 k | 51 k | 883 k |
| reviewer | K4 | ≈668 k | 5.2 M | 34 k | <1 k | 199 k | 5.0 M |
| card check | phase 5 | ≈92 k | 215 k | 6 k | <1 k | 42 k | 166 k |
| developer | K4 | ≈293 k | 2.1 M | 20 k | <1 k | 73 k | 2.0 M |
| tester | K4 | ≈76 k | 362 k | 4 k | <1 k | 30 k | 327 k |
| developer | 5.2 | ≈1.1 M | 9.3 M | 81 k | <1 k | 180 k | 9.0 M |
| developer | 5.3 | ≈993 k | 7.9 M | 78 k | <1 k | 173 k | 7.7 M |
| developer | 5.4 | ≈492 k | 3.8 M | 35 k | <1 k | 105 k | 3.7 M |
| developer | 5.5 | ≈97 k | 415 k | 8 k | <1 k | 29 k | 378 k |
| tester | phase 5 | ≈103 k | 450 k | 7 k | <1 k | 38 k | 405 k |
| reviewer | K5 | ≈562 k | 4.9 M | 30 k | <1 k | 141 k | 4.7 M |
| developer | K5 | ≈288 k | 2.1 M | 19 k | <1 k | 76 k | 2.0 M |
| tester | K5 | ≈86 k | 431 k | 5 k | <1 k | 32 k | 393 k |

## Total by task

All the agents of a task together: its developers, the code search for it, its tester when it is
checked alone; for a checkpoint, its reviewer, the fixes and their check. The check of a whole phase
belongs to the phase, not to its tasks.

| Task | Tokens, ≈ |
|---|---|
| 1.2 | ≈537 k |
| 1.3 | ≈119 k |
| 1.4 | ≈705 k |
| 1.5 | ≈396 k |
| 1.6 | ≈238 k |
| 1.7 | ≈790 k |
| 1.8 | ≈520 k |
| 1.9 | ≈369 k |
| K1 | ≈970 k |
| 2.2 | ≈180 k |
| 2.3 | ≈1.4 M |
| 2.4 | ≈1.4 M |
| 2.5 | ≈1.7 M |
| 2.6 | ≈1.6 M |
| 2.7 | ≈1.9 M |
| 2.8 | ≈1.5 M |
| K2 | ≈1.8 M |
| 3.2 | ≈1.3 M |
| 3.4 | ≈386 k |
| 3.3 | ≈1.3 M |
| 3.7 | ≈221 k |
| 3.5 | ≈294 k |
| 3.6 | ≈381 k |
| K3 | ≈1.5 M |
| 4.2 | ≈147 k |
| 4.3 | ≈669 k |
| 4.4 | ≈434 k |
| 4.7 | ≈792 k |
| 4.5 | ≈408 k |
| 4.6 | ≈583 k |
| 4.8 | ≈752 k |
| K4 | ≈1.0 M |
| 5.2 | ≈1.1 M |
| 5.3 | ≈993 k |
| 5.4 | ≈492 k |
| 5.5 | ≈97 k |
| K5 | ≈936 k |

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
