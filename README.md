# Process State and Process Management Simulator

A terminal-based C++ application demonstrating operating-system process management. It maintains process records, validates state transitions, runs a scheduling loop, and prints a summary when the simulation ends.

> This repository currently contains a command-line simulator. It is not a graphical or animated process diagram.

## Process states

The simulator uses five standard process states:

- **New** — a process has been created.
- **Ready** — the process is waiting for CPU time.
- **Running** — the scheduler has dispatched the process.
- **Waiting** — a process can be placed in a waiting state through supported simulator commands.
- **Terminated** — the process has finished or has been stopped.

The simulator records state history and checks whether requested transitions are legal.

## Scheduling

The scheduler runs in a separate thread and dispatches ready processes using priority ordering. A lower numeric priority value is selected first; process ID breaks ties. Each dispatch is limited by a time quantum (currently 2,000 ms). A process with execution time remaining is returned to the Ready state.

The simulation tracks process counts, context switches, waiting time, and turnaround time for its end-of-run summary.

## Requirements

- A C++20 compiler such as GCC.
- GNU Make.
- A POSIX-compatible terminal for the documented Makefile commands.

## Build

From the repository root:

```bash
make
```

The Makefile compiles the sources in src/ with headers from include/ and creates an executable named simulator.

## Run

```bash
./simulator
```

At startup, enter help to list the commands supported by the command-line interface. Use that output as the source of truth for command names and arguments.

## Clean generated build files

```bash
make clean
```

## Source layout

```text
.
├── include/       # Header files
├── src/
│   ├── main.cpp
│   ├── pcb.cpp
│   ├── simulator.cpp
│   ├── scheduler.cpp
│   └── cli.cpp
└── Makefile
```

## Scope and limitations

- This is an educational simulation, not a real operating-system scheduler.
- Scheduling and timing are simplified for demonstration.
- The current implementation is command-line based; no GUI, animated tokens, or visual state diagram is included in this repository version.
- Timing values are simulation measurements, not operating-system benchmarks.

## Future improvements

Potential extensions include a graphical process-state diagram, animated process tokens, configurable scheduling policies, and automated tests for legal and illegal transitions.
