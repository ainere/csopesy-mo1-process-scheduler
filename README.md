# CSOPESY MO1 – Process Scheduler and CLI

**Group Number 1**
- Choa, Bryan Erving
- Descalzo, Alberto Miguel
- La Madrid, Elkan Ainer
- Marcaida, Duncan Joseph

A command-line OS emulator with a real-time multi-core CPU scheduler (FCFS or Round Robin),
a `screen`-style process multiplexer, and CPU utilization reports.

## Entry Point

- **Main Function / Entry File:** [`src/main.cpp`](src/main.cpp) contains the `main` function.
- **Entry Class:** The `Console` class in [`src/Console.h`](src/Console.h) and [`src/Console.cpp`](src/Console.cpp) serves as the primary controller class instantiated and run by `main()`.

## Build

With CMake (Visual Studio or MinGW):

```
cmake -S . -B build
cmake --build build --config Release
```

Or with g++ directly: `build.bat` (produces `csopesy.exe`).

Run the executable from a folder containing `config.txt` (the CMake build copies it next to the exe).

## Commands

Main menu (only `initialize` and `exit` work before initializing):

| Command | Description |
| --- | --- |
| `initialize` | Read `config.txt` and start the scheduler and CPU cores |
| `screen -s <name>` | Create a process and attach to its screen |
| `screen -r <name>` | Re-attach to an unfinished process (`Process <name> not found.` otherwise) |
| `screen -ls` | CPU utilization, cores used/available, running and finished processes |
| `scheduler-start` | Generate a dummy process (`p01`, `p02`, …) every `batch-process-freq` ticks |
| `scheduler-stop` | Stop generating dummy processes |
| `report-util` | Save the `screen -ls` report to `csopesy-log.txt` |
| `clear`, `help`, `exit` | |

Inside a process screen: `process-smi` (name, ID, PRINT logs, current line / total lines, or
`Finished!`) and `exit` (back to the main menu).

## config.txt

Space-separated `key value` pairs:

| Key | Range | Notes |
| --- | --- | --- |
| `num-cpu` | 1–128 | |
| `scheduler` | `fcfs` / `rr` | quotes optional |
| `quantum-cycles` | 1–2³² | RR time slice in ticks |
| `batch-process-freq` | 1–2³² | ticks between generated processes |
| `min-ins`, `max-ins` | 1–2³² | instructions per process |
| `delay-per-exec` | 0–2³² | busy-wait ticks after each instruction (`delays-per-exec` also accepted) |
| `tick-ms` | 0–60000 | optional, not in the spec: real time per CPU tick (default 10 ms; 0 = unthrottled) |

## Design

- **Ticks and cores.** A clock thread owns the global CPU tick. Each tick it generates a process
  (if `scheduler-start` is on), wakes sleeping processes, and dispatches the ready queue onto free
  cores. Every core is its own thread; a barrier releases all cores to execute one tick of their
  process, then the clock collects the results (finished, slept, or RR quantum expired).
- **Scheduling.** FCFS runs a process until it finishes or executes `SLEEP`. RR also preempts
  after `quantum-cycles` ticks when another process is waiting. `SLEEP(X)` relinquishes the core
  for X ticks; busy-wait delay (`delay-per-exec`) keeps the core and counts toward the quantum.
- **Instructions.** `PRINT`, `DECLARE`, `ADD`, `SUBTRACT` (uint16, clamped to 0–65535, variables
  auto-declared as 0), `SLEEP`, and `FOR` nested up to 3 deep. Each process gets a random program
  whose executed line count (FOR bodies counted per repeat) is exactly its "Lines of code". Programs
  are generated from a per-process seed when the process first runs and freed when it finishes, so
  a long `scheduler-start` run doesn't hold every queued program in memory.

## Source layout

```
src/main.cpp       entry point (contains the main function)
src/Console.*      entry class (Console), main menu, screen sessions, reports
src/Config.*       config.txt parsing and validation
src/Instruction.*  instruction set and random program generator
src/Process.*      process state, interpreter, logs
src/Scheduler.*    clock thread, core threads, ready/sleep queues
src/Utils.*        string formatting and helper utilities
tests/             generator/interpreter checks (program_tests target)
```
