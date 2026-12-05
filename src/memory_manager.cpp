#include "memory_manager.hpp"

#include <algorithm>
#include <stdexcept>

MemoryManager::MemoryManager(std::vector<Process>& processes,
                             std::size_t physicalWords,
                             std::size_t pageWords,
                             ReplacementPolicy policy)
    : processes_(processes), pageWords_(pageWords), policy_(policy) {
    if (pageWords_ != PAGE_WORDS)
        throw std::invalid_argument("O gerenciador de memoria desta ISA utiliza paginas de 16 palavras.");
    if (physicalWords < pageWords_ || physicalWords % pageWords_ != 0)
        throw std::invalid_argument("A memoria fisica deve conter ao menos uma pagina completa.");
    frames_.resize(physicalWords / pageWords_);
}

Process& MemoryManager::owner(int pid) {
    const auto it = std::find_if(processes_.begin(), processes_.end(),
                                 [pid](const Process& p) { return p.pid == pid; });
    if (it == processes_.end()) throw std::logic_error("Dono de quadro inexistente.");
    return *it;
}

std::size_t MemoryManager::chooseVictim() const {
    std::size_t victim = 0;
    for (std::size_t i = 1; i < frames_.size(); ++i) {
        const auto& candidate = frames_[i];
        const auto& current = frames_[victim];
        const auto candidateKey = (policy_ == ReplacementPolicy::FIFO) ? candidate.loadedAt : candidate.lastUsed;
        const auto currentKey = (policy_ == ReplacementPolicy::FIFO) ? current.loadedAt : current.lastUsed;
        if (candidateKey < currentKey) victim = i; // Empates preservam o menor indice de quadro.
    }
    return victim;
}

std::size_t MemoryManager::ensureFrame(Process& process, std::uint16_t virtualPage) {
    if (virtualPage >= process.pageTable.size()) throw std::out_of_range("Pagina virtual invalida.");
    const int mapped = process.pageTable[virtualPage];
    if (mapped >= 0) {
        frames_[static_cast<std::size_t>(mapped)].lastUsed = ++clock_;
        return static_cast<std::size_t>(mapped);
    }

    ++totalPageFaults_;
    ++process.pageFaults;
    std::size_t frameIndex = frames_.size();
    for (std::size_t i = 0; i < frames_.size(); ++i) {
        if (!frames_[i].occupied) { frameIndex = i; break; }
    }
    if (frameIndex == frames_.size()) {
        frameIndex = chooseVictim();
        Frame& victim = frames_[frameIndex];
        Process& oldOwner = owner(victim.ownerPid);
        oldOwner.backingPages[victim.virtualPage] = victim.data;
        oldOwner.pageTable[victim.virtualPage] = -1;
    }

    Page& page = process.backingPages[virtualPage];
    Frame& frame = frames_[frameIndex];
    frame.occupied = true;
    frame.ownerPid = process.pid;
    frame.virtualPage = virtualPage;
    frame.data = page;
    frame.loadedAt = ++clock_;
    frame.lastUsed = clock_;
    process.pageTable[virtualPage] = static_cast<int>(frameIndex);
    return frameIndex;
}

Word MemoryManager::read(Process& process, std::uint16_t virtualAddress) {
    if (virtualAddress < USER_BASE) throw std::runtime_error("Protecao de memoria: acesso a area do SO.");
    ++totalReferences_;
    ++process.memoryReferences;
    const auto page = static_cast<std::uint16_t>(virtualAddress / pageWords_);
    const auto offset = static_cast<std::size_t>(virtualAddress % pageWords_);
    const auto frame = ensureFrame(process, page);
    return frames_[frame].data.words[offset];
}

void MemoryManager::write(Process& process, std::uint16_t virtualAddress, Word value) {
    if (virtualAddress < USER_BASE) throw std::runtime_error("Protecao de memoria: acesso a area do SO.");
    ++totalReferences_;
    ++process.memoryReferences;
    const auto page = static_cast<std::uint16_t>(virtualAddress / pageWords_);
    const auto offset = static_cast<std::size_t>(virtualAddress % pageWords_);
    const auto frame = ensureFrame(process, page);
    frames_[frame].data.words[offset] = value;
}

std::string MemoryManager::policyName() const {
    return policy_ == ReplacementPolicy::FIFO ? "FIFO" : "LRU";
}
