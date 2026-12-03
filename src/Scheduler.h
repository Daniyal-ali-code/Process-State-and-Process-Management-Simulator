#pragma once
// Scheduler.h - decides WHICH ready process gets the CPU. No GUI code here.

#include <QString>
#include "ProcessManager.h"

enum class SchedulingAlgorithm { FCFS, SJF, RoundRobin };

class Scheduler {
public:
    SchedulingAlgorithm algorithm() const { return algorithm_; }
    void setAlgorithm(SchedulingAlgorithm a) { algorithm_ = a; }
    int timeQuantum() const { return quantum_; }
    void setTimeQuantum(int q) { quantum_ = q < 1 ? 1 : q; }

    QString algorithmName() const;   // "FCFS", "SJF", "Round Robin"
    QString description() const;     // one-line explanation for the screen

    // Returns the PID that should run next, or -1 if the Ready queue is empty.
    int pickNext(const ProcessManager &manager) const;

private:
    SchedulingAlgorithm algorithm_ = SchedulingAlgorithm::FCFS;
    int quantum_ = 2;
};
