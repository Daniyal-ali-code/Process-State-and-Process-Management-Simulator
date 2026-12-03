#include "ProcessManager.h"

ProcessManager::ProcessManager(QObject *parent) : QObject(parent) {}

int ProcessManager::createProcess(const QString &name, int burst, int priority, int arrival,
                                  int ioAfter, int ioDuration)
{
    Process p;
    p.pid = nextPid_++;                       // PIDs are never reused
    p.name = name;
    p.burstTime = qMax(1, burst);
    p.remainingTime = p.burstTime;
    p.priority = priority;
    p.arrivalTime = qMax(0, arrival);
    p.ioAfter = (ioAfter > 0 && ioAfter < p.burstTime) ? ioAfter : 0;
    p.ioDuration = qMax(0, ioDuration);
    processes_.append(p);

    emit eventLogged(clock_, QString("%1: %2 created (burst %3, priority %4, arrival %5).")
                                 .arg(p.label(), p.name).arg(p.burstTime).arg(p.priority).arg(p.arrivalTime));
    emit processCreated(p.pid);
    emit dataChanged();
    return p.pid;
}

void ProcessManager::reset()
{
    processes_.clear();
    readyQueue_.clear();
    runningPid_ = -1;
    clock_ = 0;
    nextPid_ = 1;
    emit managerReset();
    emit dataChanged();
}

// The single gate through which every state change passes.
bool ProcessManager::changeState(Process &p, ProcessState to, const QString &message)
{
    const ProcessState from = p.state;

    if (!isValidTransition(from, to)) {
        reject(QString("Impossible transition for %1: %2 -> %3.")
                   .arg(p.label(), stateToString(from), stateToString(to)));
        return false;
    }
    if (to == ProcessState::Running && runningPid_ != -1) {
        reject("The CPU is busy: only one process can be RUNNING at a time.");
        return false;
    }

    // Leave the old state (keeps the queues consistent, also when a process is killed).
    if (from == ProcessState::Ready)   readyQueue_.removeAll(p.pid);
    if (from == ProcessState::Running) runningPid_ = -1;

    p.state = to;
    p.transitionCount++;

    // Enter the new state.
    if (to == ProcessState::Ready)      readyQueue_.append(p.pid);
    if (to == ProcessState::Running)    runningPid_ = p.pid;
    if (to == ProcessState::Terminated) p.finishTime = clock_;

    const int pid = p.pid;
    emit eventLogged(clock_, message);
    emit stateChanged(pid, from, to, message);
    emit dataChanged();
    return true;
}

bool ProcessManager::admit(int pid)
{
    Process *p = find(pid);
    if (!p) return false;
    return changeState(*p, ProcessState::Ready,
                       QString("%1: %2 admitted to the Ready queue (NEW -> READY).").arg(p->label(), p->name));
}

bool ProcessManager::dispatch(int pid)
{
    Process *p = find(pid);
    if (!p) return false;
    return changeState(*p, ProcessState::Running,
                       QString("%1: %2 has been selected by the CPU scheduler and is now executing.")
                           .arg(p->label(), p->name));
}

bool ProcessManager::preempt(const QString &reason)
{
    Process *p = find(runningPid_);
    if (!p) { reject("No process is RUNNING, so nothing can be preempted."); return false; }
    return changeState(*p, ProcessState::Ready,
                       QString("%1: %2 was preempted (%3) and moved back to READY.")
                           .arg(p->label(), p->name, reason));
}

bool ProcessManager::block(int pid, int waitTicks, const QString &reason)
{
    Process *p = find(pid);
    if (!p) return false;
    const bool ok = changeState(*p, ProcessState::Waiting,
                                QString("%1: %2 has been moved to the Waiting state (%3).")
                                    .arg(p->label(), p->name, reason));
    if (ok) {
        Process *q = find(pid);
        if (q) q->waitTicksLeft = waitTicks;
    }
    return ok;
}

bool ProcessManager::unblock(int pid, const QString &reason)
{
    Process *p = find(pid);
    if (!p) return false;
    const bool ok = changeState(*p, ProcessState::Ready,
                                QString("%1: %2 left the Waiting state (%3) and moved to READY.")
                                    .arg(p->label(), p->name, reason));
    if (ok) {
        Process *q = find(pid);
        if (q) q->waitTicksLeft = -1;
    }
    return ok;
}

bool ProcessManager::complete(int pid)
{
    Process *p = find(pid);
    if (!p) return false;
    const bool ok = changeState(*p, ProcessState::Terminated,
                                QString("%1: %2 has completed execution.").arg(p->label(), p->name));
    if (ok) {
        Process *q = find(pid);
        if (q) q->completedNormally = true;
    }
    return ok;
}

bool ProcessManager::terminate(int pid)
{
    Process *p = find(pid);
    if (!p) return false;
    if (p->state == ProcessState::Terminated) {
        reject(QString("%1 is already terminated and can never run again.").arg(p->label()));
        return false;
    }
    return changeState(*p, ProcessState::Terminated,
                       QString("%1: %2 was terminated by the user.").arg(p->label(), p->name));
}

void ProcessManager::consumeCpuUnit(int pid)
{
    Process *p = find(pid);
    if (!p || p->state != ProcessState::Running) return; // only a RUNNING process uses the CPU
    if (p->remainingTime > 0) p->remainingTime--;        // never goes below 0
    p->cpuTimeUsed++;
    emit dataChanged();
}

void ProcessManager::advanceClock()
{
    clock_++;
    for (Process &p : processes_) {
        if (p.state == ProcessState::Ready) p.readyTicks++;                      // waiting for the CPU
        if (p.state == ProcessState::Waiting && p.waitTicksLeft > 0) p.waitTicksLeft--; // I/O progresses
    }
    emit dataChanged();
}

void ProcessManager::logEvent(const QString &text) { emit eventLogged(clock_, text); }

void ProcessManager::reject(const QString &text)
{
    emit eventLogged(clock_, "Rejected: " + text);
    emit operationRejected(text);
}

const Process *ProcessManager::find(int pid) const
{
    for (const Process &p : processes_)
        if (p.pid == pid) return &p;
    return nullptr;
}

Process *ProcessManager::find(int pid)
{
    for (Process &p : processes_)
        if (p.pid == pid) return &p;
    return nullptr;
}

int ProcessManager::countInState(ProcessState state) const
{
    int n = 0;
    for (const Process &p : processes_)
        if (p.state == state) n++;
    return n;
}

int ProcessManager::completedCount() const
{
    int n = 0;
    for (const Process &p : processes_)
        if (p.state == ProcessState::Terminated && p.completedNormally) n++;
    return n;
}

int ProcessManager::killedCount() const
{
    int n = 0;
    for (const Process &p : processes_)
        if (p.state == ProcessState::Terminated && !p.completedNormally) n++;
    return n;
}

bool ProcessManager::allFinished() const
{
    if (processes_.isEmpty()) return false;
    return countInState(ProcessState::Terminated) == processes_.size();
}
