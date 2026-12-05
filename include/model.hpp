#pragma once

#include "../include/cpu/registers/register_bank.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

using Word = std::uint16_t;
constexpr std::size_t REGISTER_COUNT = RegisterBank::NUM_REGISTERS;
constexpr std::size_t VIRTUAL_ADDRESS_BITS = 16;
constexpr std::size_t PAGE_OFFSET_BITS = 4;
constexpr std::size_t PAGE_WORDS = 1u << PAGE_OFFSET_BITS;
constexpr Word USER_BASE = 0x0200;

struct Page {
    std::array<Word, PAGE_WORDS> words{};
};

struct Program {
    std::string filename;
    std::vector<Word> instructions;
    std::unordered_map<std::uint16_t, Word> initialData;
    int priority = 0;
};

enum class ProcessState { Ready, Running, Finished };

/** PCB: o contexto salvo e o mesmo CPUContext do banco de registradores original. */
struct Process {
    int pid = -1;
    std::string name;
    int priority = 0;
    std::vector<Word> instructions;
    CPUContext context{};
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
    std::uint64_t estimatedCpuCycles = 1;
    bool hasExecuted = false;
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
