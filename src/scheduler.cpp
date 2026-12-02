#include "scheduler.hpp"
#include <thread>
#include <chrono>
#include <cstdio>
#include <optional>
#include <algorithm>
#include <limits>

namespace {

void interruptible_sleep(std::atomic<bool>& running, int ms) {
    const int step = 25;
    int slept = 0;
    while (running && slept < ms) {
        std::this_thread::sleep_for(std::chrono::milliseconds(step));
        slept += step;
    }
}

std::optional<PCB> pick_next_ready(const ProcessTable& table) {
    std::optional<PCB> best;
    long best_wait = -1;
    int best_priority = std::numeric_limits<int>::max();
    const long now = now_ms();

    for (const auto& p : table.all()) {
        if (p.state != State::READY) continue;

        const long current_wait = p.waited_ms +
            (p.ready_since >= 0 ? std::max(0L, now - p.ready_since) : 0L);
        const int aging_steps = static_cast<int>(current_wait / 5000);
        const int effective_priority = std::max(0, p.priority - aging_steps);

        if (!best || effective_priority < best_priority ||
            (effective_priority == best_priority && current_wait > best_wait) ||
            (effective_priority == best_priority && current_wait == best_wait &&
             p.pid < best->pid)) {
            best = p;
            best_priority = effective_priority;
            best_wait = current_wait;
        }
    }
    return best;
}

}  // namespace

void scheduler_loop(ProcessTable& table,
                    std::atomic<bool>& running,
                    int quantum_ms) {
    quantum_ms = std::max(1, quantum_ms);
    std::printf("\n[SCHED] Scheduler started (time quantum = %d ms)\n", quantum_ms);

    while (running) {
        auto next = pick_next_ready(table);
        if (!next) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        table.add_wait_until_now(next->pid);

        if (!table.transition(next->pid, State::RUNNING)) {
            continue;
        }
        std::printf("\n[SCHED]   Dispatching %s (pid=%d): READY -> RUNNING\n",
                    next->name.c_str(), next->pid);

        int slice = std::min(quantum_ms, next->remaining_ms);
        auto t0 = std::chrono::steady_clock::now();
        interruptible_sleep(running, slice);
        auto t1 = std::chrono::steady_clock::now();
        int elapsed_ms = static_cast<int>(
            std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count());

        auto cur = table.get(next->pid);
        if (!cur) continue;

        // Re-check: the CLI may have killed the process during our sleep.
        if (cur->state != State::RUNNING) {
            continue;    // someone else moved it; stay silent
        }

        int new_remaining = std::max(0, cur->remaining_ms - elapsed_ms);
        table.set_remaining(next->pid, new_remaining);

        if (new_remaining <= 0) {
            if (table.transition(next->pid, State::TERMINATED)) {
                table.mark_finished(next->pid);
                std::printf("\n[DONE]    %s (pid=%d) finished execution: RUNNING -> TERMINATED\n",
                            next->name.c_str(), next->pid);
            }
        } else {
            if (table.transition(next->pid, State::READY)) {
                std::printf("\n[QUANTUM] %s (pid=%d) used %dms (remain=%dms) -> preempted: RUNNING -> READY\n",
                            next->name.c_str(), next->pid, elapsed_ms, new_remaining);
            }
            // if transition returned false, the CLI changed the state while we
            // were sleeping (e.g. kill) — silent is correct
        }
    }
    std::printf("\n[SCHED] Scheduler stopped.\n");
}
