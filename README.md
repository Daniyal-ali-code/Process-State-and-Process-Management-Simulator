# Process Management Simulator

Operating Systems university project: an interactive, animated simulator of the
**5-state process model** (New, Ready, Running, Waiting, Terminated) and of three
CPU scheduling algorithms (FCFS, SJF, Round Robin).

C++17, Qt 6 Widgets, Qt Graphics View, CMake, GCC. Free and open source, no internet needed.

## 1. Requirements

- C++17 compiler (GCC on Fedora; MinGW-w64 GCC on Windows)
- Qt 6 with the Widgets module
- CMake 3.16 or newer
- Ninja build system (recommended)

The project uses CMake, so the same source code and build steps work on both supported operating
systems. Build files are created in the local `build/` directory and are excluded from Git.

## 2. Build and run on Windows 10/11 (MSYS2 UCRT64)

1. Install **MSYS2** from [https://www.msys2.org/](https://www.msys2.org/).
2. Open the **MSYS2 UCRT64** terminal from the Start menu. Do not use the MSYS or MinGW 32-bit
   terminal.
3. Update MSYS2 and install the compiler and Qt dependencies:

```bash
pacman -Syu
# If the terminal closes during the update, reopen UCRT64 and run pacman -Syu again.
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-qt6-base
```

4. Clone the repository and enter the project directory:

```bash
git clone https://github.com/Daniyal-ali-code/Process-State-and-Process-Management-Simulator.git
cd Process-State-and-Process-Management-Simulator
```

5. Configure, build and run:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
./build/ProcessManagementSimulator.exe
```

Run these commands from the **MSYS2 UCRT64** terminal so CMake can find the UCRT64 compiler
and Qt 6 installation. The first build may take a few minutes.

## 3. Build and run on Fedora Workstation

Open a terminal and install the required packages:

```bash
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel
```

Clone the repository and build it:

```bash
git clone https://github.com/Daniyal-ali-code/Process-State-and-Process-Management-Simulator.git
cd Process-State-and-Process-Management-Simulator

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
./build/ProcessManagementSimulator
```

If the application does not open in a Wayland session, try the X11 Qt platform plugin:

```bash
QT_QPA_PLATFORM=xcb ./build/ProcessManagementSimulator
```

If DNF cannot find a package, check its availability for your Fedora release with
`dnf search qt6-qtbase`. The Qt package names can vary between Fedora releases.

## 4. Build notes for contributors

- Use a separate `build/` directory; do not commit generated build files.
- Re-run the CMake configure command after changing CMake configuration or adding source files.
- If you change a header containing `Q_OBJECT`, CMake's automatic MOC processing handles it.
- Before opening a pull request, build the project and manually test the affected feature on your OS.
- Keep platform-specific changes out of the shared simulation logic where possible.

## 5. Quick demonstration

1. Press **START DEMO** (Ctrl+D). Five processes (P1 Browser, P2 Music Player, P3 Text Editor,
   P4 File Manager, P5 Media Player) appear as tokens in NEW, then the simulation starts with
   **Round Robin, quantum 2**.
2. Watch the tokens travel along the arrows. Each state lights up when a token arrives.
3. Press **Presentation Mode** (F11) for a big diagram, bigger tokens, slower animation and a large explanation banner.
4. During the demo you can Pause/Resume, change Speed, click a token or table row and press
   **Block** / **Terminate**, then **Unblock**.
5. **Stop Demo** pauses and leaves the state as it is; **Restart Demo** replays the same data.

Browser and Text Editor ask for I/O after 3 and 4 CPU units, so the WAITING state is shown automatically.

## 6. Controls

| Button | Shortcut | What it does |
|---|---|---|
| Create Process | Ctrl+N | Dialog with name, burst, priority, arrival (+ optional I/O request) |
| Add 5 Sample Processes | | Random sample processes |
| Start / Pause / Resume | F5 / F6 / F7 | Automatic simulation with a QTimer |
| Schedule Next Process | F8 | Manually give the free CPU to the process chosen by the algorithm |
| Step | F9 | Advance exactly one time unit |
| Block / Unblock | Ctrl+B / Ctrl+U | RUNNING -> WAITING / WAITING -> READY |
| Terminate | Del | Terminates the selected process (or the running one) |
| Reset | Ctrl+R | Clears everything |
| START DEMO | Ctrl+D | Loads and runs the demo |
| Presentation Mode | F11 | Classroom mode (also full screen) |
| Clear Log / Export | Ctrl+L / Ctrl+E | Event log |
| Compare Algorithms | | Runs FCFS, SJF and RR on the same workload |

The algorithm and quantum can be changed only before a scheduling session starts (after Reset).

## 7. Architecture

```
src/
  Process.h/.cpp          Process struct, ProcessState enum, transition rules (no GUI)
  ProcessManager.h/.cpp   owns all processes + ready queue, the ONLY place states change,
                          sends signals (stateChanged, eventLogged, ...)  (no widgets)
  Scheduler.h/.cpp        FCFS / SJF / Round Robin: pickNext() chooses the PID  (no GUI)
  SimulationEngine.h/.cpp QTimer clock, one tick = one time unit, Gantt data, statistics
  StateDiagram.h/.cpp     QGraphicsView: nodes, arrows, animated tokens
  GanttChart.h/.cpp       paints the Gantt chart
  ProcessTableModel.h     QAbstractTableModel that reads ProcessManager
  Theme.h                 colours + dark style sheet
  MainWindow.h/.cpp       layout, buttons, log, information panel, demo, presentation mode
  main.cpp
```

**Single source of truth.** `ProcessManager` is the only code that changes `Process::state`.
Each change is validated by `isValidTransition()` and then emitted as a signal. The table,
log, statistics and diagram only *react* to those signals, so they cannot disagree.

**Animation is decoration of the data, not part of it.** When `stateChanged` arrives, the diagram
immediately updates its token lists and counters, then animates the circle along the arrow
(`QVariantAnimation` on a `QPainterPath`). If a token is moved again mid-animation, the old animation
is stopped and the new one starts from the current position; no state is ever lost. Scheduling never
waits for an animation.

### One tick (SimulationEngine::tick)
1. New processes whose arrival time has come -> READY. 2. If the CPU is idle, the scheduler picks one
(READY -> RUNNING). 3. The running process uses 1 time unit (the Gantt chart records it).
4. Clock + 1; arrivals and finished I/O are noticed. 5. The process that ran: finished -> TERMINATED;
needs I/O -> WAITING; Round Robin quantum used up and others are waiting -> READY.

### Transitions
NEW->READY, READY->RUNNING, RUNNING->READY, RUNNING->WAITING, WAITING->READY, RUNNING->TERMINATED.
Extra: the user may *kill* a NEW, READY or WAITING process (like the `kill` command); the token then
goes straight to TERMINATED. Everything else (e.g. NEW->WAITING, WAITING->RUNNING, anything out of
TERMINATED) is rejected and written to the log.

## 8. Scheduling in simple words

The **Ready queue** holds processes that could run. There is one CPU, so the scheduler must choose one.
* **FCFS**: take the process at the front of the queue. It keeps the CPU until it finishes or blocks.
* **SJF (non-preemptive)**: take the process with the smallest remaining burst. Short jobs finish early
  (low average waiting) but long jobs may wait a long time. Not preemptive: a running process is never interrupted.
* **Round Robin**: take the front of the queue, but let it run only one *time quantum*. If it is not finished
  it goes to the back of the queue. If nobody else is READY it simply continues (the log says so).

Priority is stored and displayed but none of the three algorithms uses it.
"Waiting time" in the comparison = time spent in the READY queue.
CPU utilization = busy time units / elapsed time units (simulation time, not real CPU usage).

## 9. Implemented features
Animated tokens with PID, five state nodes with counters and colours, directional arrows, destination
highlight, tidy token grid that shrinks for many processes, process table (running row highlighted),
information panel with progress bar, event log (clear/export), statistics cards (completed vs killed),
educational explanations, three schedulers, Gantt chart, algorithm comparison, speed control, demo mode
(start/stop/restart), presentation mode, keyboard shortcuts, input validation.

## 10. Viva preparation

**What is a process?** A program in execution, with its own state, remaining burst, priority, etc.
(here: the `Process` struct, a tiny Process Control Block.)

**Why five states?** A process is created (New), waits for CPU (Ready), uses it (Running), may wait for I/O
(Waiting) and ends (Terminated).

**Why can't a Waiting process go directly to Running?** When the I/O ends it must go back to the Ready queue
and the scheduler decides; only the scheduler dispatches. `isValidTransition()` enforces it.

**How do you enforce a single CPU?** `ProcessManager::changeState` refuses READY->RUNNING if `runningPid_ != -1`.

**Preemptive vs non-preemptive?** Preemptive can take the CPU away (Round Robin). FCFS and our SJF cannot.

**How does Round Robin work in your code?** `quantumUsed_` counts time units of the running process;
in `afterExecution()`, when it reaches the quantum and the queue is not empty, `preempt()` moves it to the back of the Ready queue.

**Why SJF can starve a process?** A long job may be skipped for ever if short jobs keep arriving.

**Does a Waiting process use CPU?** No: `consumeCpuUnit` only affects the RUNNING process; Waiting processes only count down their I/O.

**How do you keep animation and logic consistent?** Logic changes first and emits a signal; the diagram updates
its data at once and animates afterwards. Animations never call the scheduler.

**What is a context switch?** Giving the CPU to a different process. The comparison dialog counts dispatches.

**How is CPU utilization computed?** busy ticks / total ticks x 100, from the simulation clock.

**Why QTimer and not threads?** The simulation is a sequence of discrete steps; a timer keeps the GUI responsive and the code simple.

## 11. Testing status

- The Qt 6 GUI application has been built and launched successfully on Windows using the MSYS2
  UCRT64 toolchain.
- The demo restart and scheduler-locking fixes have been manually tested on Windows.
- Fedora build instructions are provided, but a Fedora build and runtime test have not yet been
  confirmed. Contributors using Fedora should report any distribution-specific build issues.
- The simulation logic was also checked against hand-calculated FCFS, SJF and Round Robin results,
  including process-state and ready-queue consistency checks.
