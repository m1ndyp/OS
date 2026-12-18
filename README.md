# Process scheduler library in C

A shared library (`libos.so`) that manages tasks and schedules processes like a small OS kernel. It uses fixed memory only: `malloc`, `calloc`, `realloc` and `free` are forbidden at compile time.

Course project for *Operating Systems* at FIIT STU Bratislava. The header files and the Makefile were given by the course; `scheduler.c`, `task.c` and the tests in `tests_vlastne/` are my implementation.

## Features

**Task manager** (`task.c`)
- Creating, terminating and destroying tasks in a fixed-size table, with PID reuse.
- Parent/child relations, zombie tasks and exit codes.
- Signals: `SIG_CHILD` cleans up zombie children, `SIG_TERM` terminates a task. Task 0 (init) cannot be killed.
- Error codes for a full table, invalid input and a missing parent.

**Scheduler** (`scheduler.c`) with four algorithms:

| Algorithm | Rule |
|---|---|
| Round robin | every ready task gets one tick per round |
| Round robin with priority | a task runs `priority + 1` ticks in a row |
| Lottery | a task gets `priority + 1` tickets in each draw (seeded RNG) |
| Fair share | every user gets an equal CPU share, split among their tasks by priority |

## Tests

`tests_vlastne/test.c` checks the expected behaviour, for example:
- 40 000 create/destroy cycles without leaking PIDs,
- the exact round-robin sequence with priorities (`0aaa0aaa0`),
- the lottery ratio 1 : 4 for priorities 0 and 3 (measured 4.01),
- fair share 50/50 between two users and 1 : 2 : 4 between one user's tasks.

```
./tests_vlastne/run.sh
```

## Building

Linux and GCC:

```
cp src/metadata.example src/metadata
make
```

`make` also runs the course's test suite, which exists only on the course server. Use `run.sh` for the tests above.
