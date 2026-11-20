#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

using Word = std::uint16_t;
constexpr std::size_t REGISTER_COUNT = 8;
constexpr std::size_t VIRTUAL_ADDRESS_BITS = 16;
constexpr Word USER_BASE = 0x0200;

struct Page {
    std::array<Word, 16> words{};
};

struct Program {
    std::string filename;
    std::vector<Word> instructions;
    std::unordered_map<std::uint16_t, Word> initialData;
    int priority = 0;
};

enum class ProcessState { Ready, Running, Finished };

struct Process {
    int pid = -1;
    std::string name;
    int priority = 0;
    std::vector<Word> instructions;
    std::array<Word, REGISTER_COUNT> registers{};
    Word pc = 0;
    Word ir = 0;
    std::vector<int> pageTable;
    std::unordered_map<std::uint16_t, Page> backingPages;
    ProcessState state = ProcessState::Ready;
    std::uint64_t cpuCycles = 0;
    std::uint64_t completionTime = 0;
    std::uint64_t waitingTime = 0;
    std::uint64_t contextSwitches = 0;
    std::uint64_t pageFaults = 0;
    std::uint64_t memoryReferences = 0;
    std::uint64_t readyOrder = 0;
    std::uint64_t estimatedInstructions = 1;
};

struct CoreStats {
    int coreId = 0;
    std::uint64_t busyCycles = 0;
    std::uint64_t dispatches = 0;
    std::uint64_t contextSwitches = 0;
};

struct RunMetrics {
    std::uint64_t elapsedTime = 0;
    std::uint64_t totalBusyCycles = 0;
    std::uint64_t totalMemoryReferences = 0;
    std::uint64_t totalPageFaults = 0;
    double averageWaitingTime = 0.0;
    double averageTurnaroundTime = 0.0;
    double averageCpuUtilization = 0.0;
    double throughput = 0.0;
};
