#pragma once
// SimulationEngine.h - the "clock" of the simulation. One tick = one time unit.
// It never touches widgets: it only calls ProcessManager and Scheduler.

#include <QObject>
#include <QTimer>
#include <QVector>
#include "ProcessManager.h"
#include "Scheduler.h"

class SimulationEngine : public QObject {
    Q_OBJECT
public:
    enum class RunState { Stopped, Running, Paused };

    explicit SimulationEngine(ProcessManager *manager, QObject *parent = nullptr);

    Scheduler &scheduler() { return scheduler_; }
    const Scheduler &scheduler() const { return scheduler_; }
    RunState runState() const { return runState_; }

    void start();     // Stopped -> Running (automatic scheduling)
    void pause();     // Running -> Paused   (nothing is lost)
    void resume();    // Paused  -> Running
    void reset();     // back to the initial, empty state

    void tick();              // advance ONE time unit (also used by the Step button)
    bool scheduleNext();      // manual: give the idle CPU to the next process

    void setTickIntervalMs(int ms) { timer_.setInterval(ms); }
    int tickIntervalMs() const { return timer_.interval(); }

    // Statistics (all based on simulation time, not real CPU usage).
    const QVector<int> &gantt() const { return gantt_; }  // pid per time unit, -1 = idle
    int busyTicks() const { return busyTicks_; }
    int idleTicks() const { return idleTicks_; }
    int contextSwitches() const { return contextSwitches_; }
    double cpuUtilization() const;       // percent
    bool sessionLocked() const;          // algorithm may not change during a session

signals:
    void ticked();
    void runStateChanged();
    void simulationFinished();

private:
    void admitArrivalsAndWakeups();
    bool dispatchNext();
    void afterExecution(int pid);

    ProcessManager *manager_;
    Scheduler scheduler_;
    QTimer timer_;
    RunState runState_ = RunState::Stopped;
    QVector<int> gantt_;
    int quantumUsed_ = 0;       // Round Robin: time used by the running process in its slice
    int busyTicks_ = 0;
    int idleTicks_ = 0;
    int contextSwitches_ = 0;
    int lastRunPid_ = -1;
    bool schedulerSessionStarted_ = false; // locks settings after the first successful dispatch
};

// Result of running the same workload with one algorithm (used by "Compare Algorithms").
struct ComparisonResult {
    QString algorithm;
    double avgWaiting = 0;     // average time spent in the READY queue
    double avgTurnaround = 0;  // finish time - arrival time
    int totalTime = 0;
    double utilization = 0;
    int contextSwitches = 0;
};

// Runs the SAME engine headlessly (no GUI, no timer) once per algorithm.
QVector<ComparisonResult> compareAlgorithms(const QVector<Process> &workload, int quantum);
