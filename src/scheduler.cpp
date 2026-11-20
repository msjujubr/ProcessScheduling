#include "scheduler.hpp"

#include <algorithm>
#include <stdexcept>

std::string toString(SchedulerPolicy policy) {
    switch (policy) {
        case SchedulerPolicy::FCFS: return "FCFS";
        case SchedulerPolicy::SJN: return "SJN";
        case SchedulerPolicy::RR: return "RR";
        case SchedulerPolicy::PRIORITY: return "PRIORITY";
    }
    return "UNKNOWN";
}

std::string toString(ExecutionMode mode) {
    return mode == ExecutionMode::PREEMPTIVE ? "preemptive" : "nonpreemptive";
}

SchedulerPolicy parseScheduler(const std::string& value) {
    if (value == "fcfs") return SchedulerPolicy::FCFS;
    if (value == "sjn") return SchedulerPolicy::SJN;
    if (value == "rr") return SchedulerPolicy::RR;
    if (value == "priority") return SchedulerPolicy::PRIORITY;
    throw std::invalid_argument("Escalonador inválido: " + value + " (use fcfs, sjn, rr ou priority).");
}

ExecutionMode parseMode(const std::string& value) {
    if (value == "preemptive" || value == "preemptivo") return ExecutionMode::PREEMPTIVE;
    if (value == "nonpreemptive" || value == "nao-preemptivo" || value == "non-preemptive") return ExecutionMode::NON_PREEMPTIVE;
    throw std::invalid_argument("Modo inválido: " + value + " (use preemptive ou nonpreemptive).");
}

Scheduler::Scheduler(SchedulerPolicy policy, ExecutionMode mode) : policy_(policy), mode_(mode) {}

int Scheduler::choose(const std::vector<Process>& processes, const std::vector<int>& readyQueue) const {
    if (readyQueue.empty()) return -1;
    auto better = [&](int left, int right) {
        const Process& a = processes.at(static_cast<std::size_t>(left));
        const Process& b = processes.at(static_cast<std::size_t>(right));
        switch (policy_) {
            case SchedulerPolicy::FCFS:
            case SchedulerPolicy::RR:
                return a.readyOrder < b.readyOrder;
            case SchedulerPolicy::SJN: {
                const auto remainingA = (a.estimatedInstructions > a.cpuCycles) ? a.estimatedInstructions - a.cpuCycles : 1;
                const auto remainingB = (b.estimatedInstructions > b.cpuCycles) ? b.estimatedInstructions - b.cpuCycles : 1;
                if (remainingA != remainingB) return remainingA < remainingB;
                return a.readyOrder < b.readyOrder;
            }
            case SchedulerPolicy::PRIORITY:
                if (a.priority != b.priority) return a.priority > b.priority;
                return a.readyOrder < b.readyOrder;
        }
        return a.readyOrder < b.readyOrder;
    };
    return *std::min_element(readyQueue.begin(), readyQueue.end(), better);
}
