#pragma once
// Process.h - the Process record and the rules of the 5-state model.
// This file does not depend on any GUI class.

#include <QString>

// The five classic process states.
enum class ProcessState { New = 0, Ready = 1, Running = 2, Waiting = 3, Terminated = 4 };

QString stateToString(ProcessState state);                          // "READY", ...
QString stateExplanation(ProcessState state);                       // short teaching text
bool isValidTransition(ProcessState from, ProcessState to);         // the transition rules
bool isKillTransition(ProcessState from, ProcessState to);          // user kills a non-running process
QString transitionExplanation(ProcessState from, ProcessState to); // why this move happens

// One simulated process (a very small "Process Control Block").
struct Process {
    int pid = 0;
    QString name;
    int burstTime = 1;      // total CPU time needed
    int remainingTime = 1;  // CPU time still needed (never below 0)
    int priority = 1;       // shown for information (the 3 algorithms do not use it)
    int arrivalTime = 0;    // simulation time at which the process may enter READY

    int ioAfter = 0;        // after this much CPU time the process asks for I/O (0 = never)
    int ioDuration = 0;     // how many time units the I/O takes
    bool ioDone = false;    // the I/O request happens only once

    ProcessState state = ProcessState::New;
    int cpuTimeUsed = 0;
    int transitionCount = 0;
    int waitTicksLeft = -1; // WAITING: ticks left until I/O ends, -1 = waits for manual Unblock
    int readyTicks = 0;     // time spent in the READY queue (the "waiting time" of scheduling theory)
    int finishTime = -1;
    bool completedNormally = false; // false for a process killed by the user

    QString label() const { return QString("P%1").arg(pid); }
    int progressPercent() const { return burstTime > 0 ? (burstTime - remainingTime) * 100 / burstTime : 100; }
};
