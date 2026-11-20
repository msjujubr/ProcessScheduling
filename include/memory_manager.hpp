#pragma once

#include "model.hpp"
#include <cstdint>
#include <string>
#include <vector>

enum class ReplacementPolicy { FIFO, LRU };

class MemoryManager {
public:
    MemoryManager(std::vector<Process>& processes,
                  std::size_t physicalWords,
                  std::size_t pageWords,
                  ReplacementPolicy policy);

    Word read(Process& process, std::uint16_t virtualAddress);
    void write(Process& process, std::uint16_t virtualAddress, Word value);

    std::size_t pageWords() const { return pageWords_; }
    std::size_t frameCount() const { return frames_.size(); }
    std::size_t physicalWords() const { return frames_.size() * pageWords_; }
    std::uint64_t pageFaults() const { return totalPageFaults_; }
    std::uint64_t references() const { return totalReferences_; }
    std::string policyName() const;

private:
    struct Frame {
        bool occupied = false;
        int ownerPid = -1;
        std::uint16_t virtualPage = 0;
        Page data{};
        std::uint64_t loadedAt = 0;
        std::uint64_t lastUsed = 0;
    };

    std::vector<Process>& processes_;
    std::vector<Frame> frames_;
    std::size_t pageWords_;
    ReplacementPolicy policy_;
    std::uint64_t clock_ = 0;
    std::uint64_t totalPageFaults_ = 0;
    std::uint64_t totalReferences_ = 0;

    std::size_t ensureFrame(Process& process, std::uint16_t virtualPage);
    std::size_t chooseVictim() const;
    Process& owner(int pid);
};
