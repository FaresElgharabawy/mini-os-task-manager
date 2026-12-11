# Mini OS Task Manager

CSE233 Operating Systems, Fall 2026-2027, Galala University. Group 01, Category 2 (Mini OS Task Manager).

| | |
|---|---|
| Team leader | Fares Hisham, 224121681 |
| Members | Abdelrahman Mohamed 224123369, Ahmed Hany 224111844, Esraa Mohamed 224118590, Yara Amr 224102405 |
| Language | C (POSIX), Linux |

Four phases of one project, each a standalone C file. Every file compiles and runs on its own.

## The four phases

| Phase | File | Focus | Lines | Marks |
|---|---|---|---|---|
| 1 | `phases/phase1_processes.c` | Processes and system calls | 125 | 6 |
| 2 | `phases/phase2_ipc_threads.c` | IPC, threads and synchronization | 147 | 7 |
| 3 | `phases/phase3_scheduling_memory_storage.c` | Scheduling, memory and storage | 167 | 7 |
| 4 | `phases/phase4_integration.c` | Integration: the whole pipeline | 214 | 10 |

## Build and run

```
make
./phase4_integration
```

`make` builds all four with `-std=c11 -Wall -Wextra -pthread`. Every phase runs on its own:

```
./phase1_processes     # type commands, then 'run'
./phase2_ipc_threads
./phase3_scheduling_memory_storage
./phase4_integration
```

Phase 1 reads commands from the keyboard. Phases 2 to 4 carry their own task list, so they just run.

## What each phase does

### Phase 1, processes and system calls

The controller reads up to ten commands, forks one child per task, runs each command with `execvp`, reaps each child with `waitpid`, and prints a summary with PIDs and exit statuses.

### Phase 2, IPC, threads and synchronization

A producer child process sends four tasks to the controller through a `pipe()`. The controller stores them in a shared queue protected by one `pthread_mutex_t`, and two worker threads take tasks from it by advancing a shared index under the lock. Each worker forks, runs the command with `execvp`, waits for the child with `waitpid` and records the exit status, then prints the summary table.

### Phase 3, scheduling, memory and storage

The producer sends the tasks through the pipe as in phase 2. The controller orders them shortest-job-first by burst time, then runs them in that order on a simulated clock. Before a task runs it reserves frames from a shared pool of 16 with `allocate_memory`, and `free_memory` gives them back when it finishes; both are guarded by a mutex. Bursts are simulated with `usleep`. It prints the SJF order, a per-task table with start, waiting and turnaround time, and writes `phase3_report.txt`.

### Phase 4, integration

Everything in one pipeline. The producer sends the tasks through the pipe, the controller orders them SJF, and two worker threads pick them up: each worker takes the next task, reserves its frames, forks, `execvp`s the command, waits for the child, records the exit status, frees the frames, and prints the stage lines as it goes. Waiting and turnaround come from a shared clock. The run ends with a table of every task, its worker, child PID, exit status, waiting and turnaround, and writes `phase4_report.txt`.

## Minimum requirements, requirement by requirement

| Guideline requirement | Where it is met |
|---|---|
| Two or more cooperating processes | phase 1 controller and children; phases 2 to 4 controller, producer and children |
| `fork()`, `exec()`, `wait()` or `waitpid()` | phases 1, 2 and 4 |
| At least one IPC mechanism | phases 2, 3 and 4, `pipe()` between the producer and the controller |
| At least two concurrent threads | phase 2 and phase 4, two worker threads each |
| At least one mutex or semaphore | phase 2 queue mutex; phase 3 and 4 memory mutex, plus the queue mutex in phase 4 |
| At least one scheduling algorithm | phase 3 and phase 4, shortest job first over burst time |
| Dynamic allocation and deallocation with a meaningful memory component | phase 3 and phase 4, frame allocation and release from a shared pool |
| File reading, writing and persistent storage | `phase3_report.txt` and `phase4_report.txt` written each run |

## Evidence

`evidence/` holds one real run of every phase, produced by `scripts/run-phases.sh`, plus the two report files the programs wrote.

| File | Run |
|---|---|
| `phase1.log` | 4 commands, one child each, summary with PIDs |
| `phase2.log` | pipe, shared queue, two workers, four tasks, summary table |
| `phase3.log`, `phase3_report.txt` | SJF order 4 2 1 3, frames allocated and freed, waiting and turnaround |
| `phase4.log`, `phase4_report.txt` | full pipeline, two workers, child PIDs, waiting and turnaround |

Reproduce them with:

```
sh scripts/run-phases.sh
```

`make evidence` rebuilds all four and then runs the same script.

## What to say

Plain sentences for the discussion, one short set per phase.

**Phase 1.** The program reads commands from the user, then for each one calls `fork()` to create a child process and `execvp()` inside the child to run that command. The parent waits for every child with `waitpid()` and reads its exit status, then prints a table with each task's PID and result. The run proves I can create processes, run a program inside them and collect their exit statuses without leaving zombies behind.

**Phase 2.** A producer process sends the task list to the controller through a `pipe()`, so the two processes exchange data through the kernel. The controller keeps the tasks in a shared queue protected by a mutex, and two worker threads take tasks from it, each one forking a child, running the command with `execvp` and waiting for it with `waitpid`. The run proves the tasks are shared safely between the threads and that every child is reaped with its exit status.

**Phase 3.** This phase is about scheduling and memory. The tasks arrive through the pipe, get ordered shortest-job-first by burst time, and then run one at a time on a simulated clock: each task reserves frames from a shared pool of sixteen before it starts and gives them back when it finishes, and the pool is protected by a mutex. The table shows each task's start, waiting and turnaround time, and the whole run is written to a report file. The run proves the SJF order and that memory is reserved and released around every task.

**Phase 4.** This phase puts the pipeline together. The tasks come through the pipe, the controller orders them SJF, and two worker threads pick them up: each worker reserves the task's frames, forks a child, runs the command with `execvp`, waits for it, records the exit status, frees the frames and moves to the next task. Waiting and turnaround come from one shared clock, and the final table shows the worker, the child PID, the exit status and the two times. The run proves the whole path from submission to report with real processes.

## Notes for the discussion

- Burst times are estimates, not measured CPU time, so the SJF results are only as good as those estimates.
- In phase 3 the bursts are simulated with `usleep`, so the clock is a model of execution, not real execution.
- In phase 1 the `[Controller] Created child` lines repeat. The parent prints without flushing and each `fork()` copies the unflushed stdout buffer into the child, so later children write the same line again.
