#include "SimulationEngine.h"

SimulationEngine::SimulationEngine(ProcessManager *manager, QObject *parent)
    : QObject(parent), manager_(manager)
{
    timer_.setInterval(1000);
    connect(&timer_, &QTimer::timeout, this, &SimulationEngine::tick);
}

void SimulationEngine::start()
{
    if (runState_ != RunState::Stopped) return;
    runState_ = RunState::Running;
    timer_.start();
    emit runStateChanged();
}

void SimulationEngine::pause()
{
    if (runState_ != RunState::Running) return;
    timer_.stop();
    runState_ = RunState::Paused;
    emit runStateChanged();
}

void SimulationEngine::resume()
{
    if (runState_ != RunState::Paused) return;
    runState_ = RunState::Running;
    timer_.start();
    emit runStateChanged();
}

void SimulationEngine::reset()
{
    timer_.stop();
    runState_ = RunState::Stopped;
    gantt_.clear();
    quantumUsed_ = busyTicks_ = idleTicks_ = contextSwitches_ = 0;
    lastRunPid_ = -1;
    schedulerSessionStarted_ = false;
    manager_->reset();
    emit runStateChanged();
    emit ticked();
}

double SimulationEngine::cpuUtilization() const
{
    const int total = busyTicks_ + idleTicks_;
    return total == 0 ? 0.0 : 100.0 * busyTicks_ / total;
}

bool SimulationEngine::sessionLocked() const
{
    // Manual dispatch can start a session before the simulation clock advances.
    return schedulerSessionStarted_;
}

// ONE time unit of simulation. The order of the steps is important:
//   1. processes whose arrival time has come enter READY
//   2. if the CPU is idle, the scheduler picks a READY process
//   3. the running process uses 1 unit of CPU (or the CPU stays idle)
//   4. the clock moves forward; new arrivals / finished I/O are noticed
//   5. decide what happens to the process that just ran:
//      finished -> TERMINATED, needs I/O -> WAITING, quantum over -> READY
void SimulationEngine::tick()
{
    admitArrivalsAndWakeups();
    if (manager_->runningPid() == -1) dispatchNext();

    const int pid = manager_->runningPid();
    gantt_.append(pid);                       // the Gantt chart records the real CPU usage
    if (pid != -1) {
        manager_->consumeCpuUnit(pid);
        quantumUsed_++;
        busyTicks_++;
    } else {
        idleTicks_++;
    }

    manager_->advanceClock();
    admitArrivalsAndWakeups();                // arrivals at this moment queue BEFORE a preempted process
    if (pid != -1) afterExecution(pid);

    emit ticked();

    if (manager_->allFinished() && runState_ != RunState::Stopped) {
        timer_.stop();
        runState_ = RunState::Stopped;
        emit runStateChanged();
        emit simulationFinished();
    }
}

// Manual "Schedule Next": only works when the CPU is free.
bool SimulationEngine::scheduleNext()
{
    admitArrivalsAndWakeups();
    if (manager_->runningPid() != -1) {
        manager_->reject("The CPU is busy. Block or terminate the running process (or let it finish) first.");
        return false;
    }
    if (!dispatchNext()) {
        manager_->reject("There is no process in the Ready queue.");
        return false;
    }
    return true;
}

void SimulationEngine::admitArrivalsAndWakeups()
{
    // Copy the PIDs first, because states change while we loop.
    QVector<int> pids;
    for (const Process &p : manager_->processes()) pids.append(p.pid);

    for (int pid : pids) {
        const Process *p = manager_->find(pid);
        if (!p) continue;
        if (p->state == ProcessState::New && p->arrivalTime <= manager_->clock())
            manager_->admit(pid);
        else if (p->state == ProcessState::Waiting && p->waitTicksLeft == 0)
            manager_->unblock(pid, "I/O finished");
    }
}

bool SimulationEngine::dispatchNext()
{
    const int pid = scheduler_.pickNext(*manager_);
    if (pid == -1) return false;

    const Process *p = manager_->find(pid);
    manager_->logEvent(QString("%1 selected by %2 scheduler.").arg(p->label(), scheduler_.algorithmName()));
    if (!manager_->dispatch(pid)) return false;

    schedulerSessionStarted_ = true;
    quantumUsed_ = 0;
    if (pid != lastRunPid_) contextSwitches_++;
    lastRunPid_ = pid;
    return true;
}

void SimulationEngine::afterExecution(int pid)
{
    Process *p = manager_->find(pid);
    if (!p || p->state != ProcessState::Running) return;

    if (p->remainingTime == 0) {                       // 1. finished
        manager_->complete(pid);
    } else if (p->ioAfter > 0 && !p->ioDone && p->cpuTimeUsed >= p->ioAfter) { // 2. I/O request
        p->ioDone = true;
        manager_->block(pid, qMax(1, p->ioDuration), "waiting for I/O");
    } else if (scheduler_.algorithm() == SchedulingAlgorithm::RoundRobin
               && quantumUsed_ >= scheduler_.timeQuantum()) {                    // 3. quantum expired
        if (manager_->readyQueue().isEmpty()) {
            manager_->logEvent(QString("%1 quantum expired, but no other process is READY - it continues.")
                                   .arg(p->label()));
            quantumUsed_ = 0;
        } else {
            manager_->preempt("time quantum expired");
        }
    }
}

QVector<ComparisonResult> compareAlgorithms(const QVector<Process> &workload, int quantum)
{
    QVector<ComparisonResult> results;
    if (workload.isEmpty()) return results;

    const SchedulingAlgorithm algorithms[] = {SchedulingAlgorithm::FCFS, SchedulingAlgorithm::SJF,
                                              SchedulingAlgorithm::RoundRobin};
    for (SchedulingAlgorithm alg : algorithms) {
        ProcessManager manager;           // a private copy of the whole simulation
        SimulationEngine engine(&manager);
        engine.scheduler().setAlgorithm(alg);
        engine.scheduler().setTimeQuantum(quantum);
        for (const Process &p : workload)
            manager.createProcess(p.name, p.burstTime, p.priority, p.arrivalTime, p.ioAfter, p.ioDuration);

        int guard = 0;
        while (!manager.allFinished() && guard++ < 100000) engine.tick();

        double waiting = 0, turnaround = 0;
        for (const Process &p : manager.processes()) {
            waiting += p.readyTicks;
            turnaround += p.finishTime - p.arrivalTime;
        }
        const int n = static_cast<int>(manager.processes().size());
        ComparisonResult r;
        r.algorithm = engine.scheduler().algorithmName();
        r.avgWaiting = waiting / n;
        r.avgTurnaround = turnaround / n;
        r.totalTime = manager.clock();
        r.utilization = engine.cpuUtilization();
        r.contextSwitches = engine.contextSwitches();
        results.append(r);
    }
    return results;
}
