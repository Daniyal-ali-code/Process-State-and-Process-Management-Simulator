#include "Scheduler.h"

QString Scheduler::algorithmName() const
{
    switch (algorithm_) {
    case SchedulingAlgorithm::FCFS:       return "FCFS";
    case SchedulingAlgorithm::SJF:        return "SJF";
    case SchedulingAlgorithm::RoundRobin: return "Round Robin";
    }
    return "?";
}

QString Scheduler::description() const
{
    switch (algorithm_) {
    case SchedulingAlgorithm::FCFS:
        return "FCFS: first in the Ready queue runs first, until it finishes or blocks (non-preemptive).";
    case SchedulingAlgorithm::SJF:
        return "SJF (non-preemptive): the Ready process with the smallest remaining burst runs next.";
    case SchedulingAlgorithm::RoundRobin:
        return QString("Round Robin: each process runs at most %1 time unit(s), then goes to the back of the queue.")
            .arg(quantum_);
    }
    return "";
}

// FCFS and Round Robin both take the process at the FRONT of the Ready queue
// (the queue is already in the order processes became ready).
// SJF scans the queue and takes the smallest remaining burst; ties keep queue order.
int Scheduler::pickNext(const ProcessManager &manager) const
{
    const QVector<int> &queue = manager.readyQueue();
    if (queue.isEmpty()) return -1;

    if (algorithm_ == SchedulingAlgorithm::SJF) {
        int bestPid = queue.first();
        int bestRemaining = manager.find(bestPid)->remainingTime;
        for (int pid : queue) {
            const Process *p = manager.find(pid);
            if (p && p->remainingTime < bestRemaining) {
                bestPid = pid;
                bestRemaining = p->remainingTime;
            }
        }
        return bestPid;
    }
    return queue.first();
}
