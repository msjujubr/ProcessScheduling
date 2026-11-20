#pragma once

#include "model.hpp"
#include <string>
#include <vector>

enum class SchedulerPolicy { FCFS, SJN, RR, PRIORITY };
enum class ExecutionMode { NON_PREEMPTIVE, PREEMPTIVE };

std::string toString(SchedulerPolicy policy);
std::string toString(ExecutionMode mode);
SchedulerPolicy parseScheduler(const std::string& value);
ExecutionMode parseMode(const std::string& value);

class Scheduler {
public:
    Scheduler(SchedulerPolicy policy, ExecutionMode mode);
    int choose(const std::vector<Process>& processes,
               const std::vector<int>& readyQueue) const;
    bool isPreemptive() const { return mode_ == ExecutionMode::PREEMPTIVE; }

private:
    SchedulerPolicy policy_;
    ExecutionMode mode_;
};
