#pragma once
// ProcessManager.h - owns every process and is the ONLY place where a state may change.
//
// It is the "single source of truth": the diagram, table, log and statistics
// all listen to the signals sent from here. It has no GUI widgets in it.

#include <QObject>
#include <QString>
#include <QVector>
#include "Process.h"

class ProcessManager : public QObject {
    Q_OBJECT
public:
    explicit ProcessManager(QObject *parent = nullptr);

    // ---- creating / clearing ----
    int createProcess(const QString &name, int burst, int priority, int arrival,
                      int ioAfter = 0, int ioDuration = 0);
    void reset();

    // ---- the state transitions (each one is validated) ----
    bool admit(int pid);                                   // NEW      -> READY
    bool dispatch(int pid);                                // READY    -> RUNNING
    bool preempt(const QString &reason);                   // RUNNING  -> READY
    bool block(int pid, int waitTicks, const QString &reason); // RUNNING -> WAITING (-1 = manual unblock)
    bool unblock(int pid, const QString &reason);          // WAITING  -> READY
    bool complete(int pid);                                // RUNNING  -> TERMINATED (finished)
    bool terminate(int pid);                               // any live state -> TERMINATED (user)

    // ---- time bookkeeping (called by the SimulationEngine) ----
    void consumeCpuUnit(int pid);   // the running process uses 1 time unit of CPU
    void advanceClock();            // clock + 1, update ready/wait counters

    void logEvent(const QString &text);
    void reject(const QString &text); // an operation was refused

    // ---- read-only access ----
    const QVector<Process> &processes() const { return processes_; }
    const QVector<int> &readyQueue() const { return readyQueue_; }
    const Process *find(int pid) const;
    Process *find(int pid);
    int runningPid() const { return runningPid_; }   // -1 = CPU idle
    int clock() const { return clock_; }
    int countInState(ProcessState state) const;
    int completedCount() const;
    int killedCount() const;
    bool allFinished() const;

signals:
    void processCreated(int pid);
    void stateChanged(int pid, ProcessState from, ProcessState to, const QString &message);
    void eventLogged(int time, const QString &text);
    void operationRejected(const QString &text);
    void managerReset();
    void dataChanged(); // anything changed: refresh tables and statistics

private:
    bool changeState(Process &p, ProcessState to, const QString &message);

    QVector<Process> processes_;
    QVector<int> readyQueue_;  // PIDs in READY, in the order they entered
    int runningPid_ = -1;      // only ONE process may be RUNNING (single CPU)
    int clock_ = 0;
    int nextPid_ = 1;
};
