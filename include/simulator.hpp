#pragma once

#include "memory_manager.hpp"
#include "scheduler.hpp"
#include "../include/cpu/cpu.hpp"
#include <filesystem>
#include <string>
#include <vector>

struct SimulationConfig {
    int cores = 4;
    std::uint64_t quantum = 4;
    std::size_t physicalMemoryWords = 256;
    std::size_t pageWords = 16;
    SchedulerPolicy scheduler = SchedulerPolicy::RR;
    ExecutionMode mode = ExecutionMode::PREEMPTIVE;
    ReplacementPolicy replacement = ReplacementPolicy::LRU;
    std::filesystem::path outputDirectory = "results";
};

class Simulator {
public:
    Simulator(std::vector<Process> processes, SimulationConfig config);
    RunMetrics run();

private:
    struct Core {
        int id = 0;
        int processIndex = -1;
        std::uint64_t quantumUsed = 0;
        std::uint64_t instructionCyclesRemaining = 0;
        CPU cpu;
        int lastProcessIndex = -1;
        bool contextSwitchPending = false;
        CoreStats stats;
    };

    std::vector<Process> processes_;
    SimulationConfig config_;
    std::vector<Core> cores_;
    std::vector<int> readyQueue_;
    std::vector<std::string> events_;
    std::uint64_t time_ = 0;
    std::uint64_t enqueueCounter_ = 0;
    MemoryManager memory_;
    Scheduler scheduler_;

    std::uint64_t executeInstruction(Core& core, Process& process);
    void dispatchIdleCores();
    void logEvent(const std::string& message);
    void writeResults(const RunMetrics& metrics) const;
};
