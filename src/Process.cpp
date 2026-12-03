#include "Process.h"

QString stateToString(ProcessState state)
{
    switch (state) {
    case ProcessState::New:        return "NEW";
    case ProcessState::Ready:      return "READY";
    case ProcessState::Running:    return "RUNNING";
    case ProcessState::Waiting:    return "WAITING";
    case ProcessState::Terminated: return "TERMINATED";
    }
    return "?";
}

QString stateExplanation(ProcessState state)
{
    switch (state) {
    case ProcessState::New:
        return "A process has just been created. It has not yet entered the Ready Queue.";
    case ProcessState::Ready:
        return "The process is prepared to execute and is waiting for CPU allocation.";
    case ProcessState::Running:
        return "The CPU is currently executing this process. On a single CPU only one process can be here.";
    case ProcessState::Waiting:
        return "The process is waiting for an event or I/O operation. It does not use the CPU while waiting.";
    case ProcessState::Terminated:
        return "The process has finished execution or has been terminated. It can never run again.";
    }
    return "";
}

// The rules of the model. Every state change in the program is checked here.
bool isValidTransition(ProcessState from, ProcessState to)
{
    switch (from) {
    case ProcessState::New:
        return to == ProcessState::Ready || to == ProcessState::Terminated;   // admit / kill
    case ProcessState::Ready:
        return to == ProcessState::Running || to == ProcessState::Terminated; // dispatch / kill
    case ProcessState::Running:
        return to == ProcessState::Ready || to == ProcessState::Waiting
            || to == ProcessState::Terminated;                                // preempt / block / exit
    case ProcessState::Waiting:
        return to == ProcessState::Ready || to == ProcessState::Terminated;   // wake-up / kill
    case ProcessState::Terminated:
        return false;                                                         // dead for ever
    }
    return false;
}

// Only RUNNING -> TERMINATED is a "normal" ending. The others are the user killing a process.
bool isKillTransition(ProcessState from, ProcessState to)
{
    return to == ProcessState::Terminated && from != ProcessState::Running;
}

QString transitionExplanation(ProcessState from, ProcessState to)
{
    if (isKillTransition(from, to))
        return "The process was killed by the user, so it left the system without finishing.";
    if (from == ProcessState::New && to == ProcessState::Ready)
        return "The OS admitted the process. It now waits in the Ready queue for the CPU.";
    if (from == ProcessState::Ready && to == ProcessState::Running)
        return "The scheduler gave the CPU to this process (this is called a dispatch).";
    if (from == ProcessState::Running && to == ProcessState::Ready)
        return "The process was preempted: it goes back to the end of the Ready queue.";
    if (from == ProcessState::Running && to == ProcessState::Waiting)
        return "The process needs I/O or an event, so it gives up the CPU and waits.";
    if (from == ProcessState::Waiting && to == ProcessState::Ready)
        return "The awaited event happened. The process can compete for the CPU again.";
    if (from == ProcessState::Running && to == ProcessState::Terminated)
        return "The process finished all of its work and left the system.";
    return "";
}
