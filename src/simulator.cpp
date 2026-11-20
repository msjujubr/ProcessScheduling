#include "simulator.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {
std::string hexWord(Word value) {
    std::ostringstream out;
    out << "0x" << std::uppercase << std::hex << std::setw(4) << std::setfill('0') << value;
    return out.str();
}
}

Simulator::Simulator(std::vector<Process> processes, SimulationConfig config)
    : processes_(std::move(processes)), config_(std::move(config)),
      memory_(processes_, config_.physicalMemoryWords, config_.pageWords, config_.replacement),
      scheduler_(config_.scheduler, config_.mode) {
    if (config_.cores < 1) throw std::invalid_argument("A quantidade de núcleos deve ser positiva.");
    if (config_.quantum < 1) throw std::invalid_argument("O quantum deve ser positivo.");
    if (processes_.empty()) throw std::invalid_argument("O lote inicial está vazio.");

    cores_.resize(static_cast<std::size_t>(config_.cores));
    for (std::size_t i = 0; i < cores_.size(); ++i) {
        cores_[i].id = static_cast<int>(i);
        cores_[i].stats.coreId = static_cast<int>(i);
    }

    for (std::size_t i = 0; i < processes_.size(); ++i) {
        auto& process = processes_[i];
        process.pid = static_cast<int>(i);
        if (config_.pageWords != 16) throw std::invalid_argument("Esta versão inicial fixa páginas de 16 palavras (4 bits de deslocamento).");
        process.pageTable.assign(1u << (VIRTUAL_ADDRESS_BITS - 4), -1);
        process.pc = USER_BASE;
        process.estimatedInstructions = std::max<std::uint64_t>(1, process.instructions.size());
        process.readyOrder = enqueueCounter_++;
        for (std::size_t address = 0; address < process.instructions.size(); ++address) {
            const auto virtualAddress = static_cast<std::uint16_t>(USER_BASE + address);
            const auto page = static_cast<std::uint16_t>(virtualAddress / config_.pageWords);
            const auto offset = static_cast<std::size_t>(virtualAddress % config_.pageWords);
            process.backingPages[page].words[offset] = process.instructions[address];
        }
        process.state = ProcessState::Ready;
        readyQueue_.push_back(static_cast<int>(i));
    }
}

void Simulator::logEvent(const std::string& message) {
    std::ostringstream line;
    line << "t=" << time_ << " " << message;
    events_.push_back(line.str());
}

void Simulator::dispatchIdleCores() {
    for (auto& core : cores_) {
        if (core.processIndex != -1 || readyQueue_.empty()) continue;
        const int selected = scheduler_.choose(processes_, readyQueue_);
        readyQueue_.erase(std::find(readyQueue_.begin(), readyQueue_.end(), selected));
        Process& process = processes_.at(static_cast<std::size_t>(selected));
        process.state = ProcessState::Running;
        if (core.lastProcessIndex != -1 && (core.lastProcessIndex != selected || core.contextSwitchPending)) {
            ++process.contextSwitches;
            ++core.stats.contextSwitches;
            logEvent("contexto: CORE" + std::to_string(core.id) + " -> PID " + std::to_string(selected));
        }
        core.processIndex = selected;
        core.quantumUsed = 0;
        core.lastProcessIndex = selected;
        core.contextSwitchPending = false;
        ++core.stats.dispatches;
        logEvent("dispatch: CORE" + std::to_string(core.id) + " executa PID " + std::to_string(selected) + " (" + process.name + ")");
    }
}

bool Simulator::executeOne(Process& process) {
    if (process.pc < USER_BASE) throw std::runtime_error("PC tentou acessar a área reservada do sistema.");
    process.ir = memory_.read(process, process.pc);
    const Word instruction = process.ir;
    const auto opcode = static_cast<unsigned>((instruction >> 12) & 0xF);
    const auto a = static_cast<unsigned>((instruction >> 8) & 0xF);
    const auto b = static_cast<unsigned>((instruction >> 4) & 0xF);
    const auto c = static_cast<unsigned>(instruction & 0xF);
    const auto lowByte = static_cast<std::uint8_t>(instruction & 0xFF);
    const auto lowTwelve = static_cast<std::uint16_t>(instruction & 0x0FFF);

    process.pc = static_cast<Word>(process.pc + 1);
    switch (opcode) {
        case 0x1: // LOAD Ra, [endereco de 8 bits]
            if (a >= REGISTER_COUNT) throw std::runtime_error("Registrador inválido em LOAD.");
            process.registers[a] = memory_.read(process, static_cast<std::uint16_t>(USER_BASE + lowByte));
            break;
        case 0x2: // ADD Ra, Rb, Rc
            if (a >= REGISTER_COUNT || b >= REGISTER_COUNT || c >= REGISTER_COUNT) throw std::runtime_error("Registrador inválido em ADD.");
            process.registers[a] = static_cast<Word>(process.registers[b] + process.registers[c]);
            break;
        case 0x3: // STORE Ra, [endereco de 8 bits]
            if (a >= REGISTER_COUNT) throw std::runtime_error("Registrador inválido em STORE.");
            memory_.write(process, static_cast<std::uint16_t>(USER_BASE + lowByte), process.registers[a]);
            break;
        case 0x4: // SUB Ra, Rb, Rc
            if (a >= REGISTER_COUNT || b >= REGISTER_COUNT || c >= REGISTER_COUNT) throw std::runtime_error("Registrador inválido em SUB.");
            process.registers[a] = static_cast<Word>(process.registers[b] - process.registers[c]);
            break;
        case 0x5: // AND Ra, Rb, Rc
            if (a >= REGISTER_COUNT || b >= REGISTER_COUNT || c >= REGISTER_COUNT) throw std::runtime_error("Registrador inválido em AND.");
            process.registers[a] = static_cast<Word>(process.registers[b] & process.registers[c]);
            break;
        case 0x6: // OR Ra, Rb, Rc
            if (a >= REGISTER_COUNT || b >= REGISTER_COUNT || c >= REGISTER_COUNT) throw std::runtime_error("Registrador inválido em OR.");
            process.registers[a] = static_cast<Word>(process.registers[b] | process.registers[c]);
            break;
        case 0x7: { // BEQ Ra, Rb, deslocamento relativo com sinal de 4 bits
            if (a >= REGISTER_COUNT || b >= REGISTER_COUNT) throw std::runtime_error("Registrador inválido em BEQ.");
            if (process.registers[a] == process.registers[b]) {
                const int offset = (c & 0x8u) ? static_cast<int>(c) - 16 : static_cast<int>(c);
                process.pc = static_cast<Word>(static_cast<int>(process.pc) + offset);
            }
            break;
        }
        case 0x8: // JUMP endereco virtual absoluto de 12 bits
            process.pc = static_cast<Word>(USER_BASE + lowTwelve);
            break;
        case 0xF: // HALT
            return true;
        default:
            throw std::runtime_error("Opcode não reconhecido " + hexWord(instruction) + " em " + process.name + " (PC=" + std::to_string(process.pc - 1) + ").");
    }
    return false;
}

RunMetrics Simulator::run() {
    std::size_t finished = 0;
    while (finished < processes_.size()) {
        dispatchIdleCores();
        bool anyBusy = false;

        for (auto& core : cores_) {
            if (core.processIndex == -1) continue;
            anyBusy = true;
            Process& process = processes_.at(static_cast<std::size_t>(core.processIndex));
            bool halted = false;
            try {
                halted = executeOne(process);
            } catch (const std::exception& error) {
                throw std::runtime_error("Falha ao executar PID " + std::to_string(process.pid) + " (" + process.name + "): " + error.what());
            }
            ++process.cpuCycles;
            ++core.stats.busyCycles;
            ++core.quantumUsed;

            if (halted) {
                process.state = ProcessState::Finished;
                process.completionTime = time_ + 1;
                logEvent("finalizacao: PID " + std::to_string(process.pid) + " no CORE" + std::to_string(core.id));
                ++finished;
                core.processIndex = -1;
                core.quantumUsed = 0;
            } else if (config_.mode == ExecutionMode::PREEMPTIVE && core.quantumUsed >= config_.quantum) {
                process.state = ProcessState::Ready;
                process.readyOrder = enqueueCounter_++;
                readyQueue_.push_back(core.processIndex);
                logEvent("preempcao: PID " + std::to_string(process.pid) + " apos quantum=" + std::to_string(config_.quantum));
                core.processIndex = -1;
                core.quantumUsed = 0;
                core.contextSwitchPending = true;
            }
        }

        if (!anyBusy) {
            if (finished < processes_.size()) throw std::logic_error("Deadlock: existem processos pendentes, mas nenhum núcleo ocupado ou processo pronto.");
            break;
        }
        ++time_;
    }

    RunMetrics metrics;
    metrics.elapsedTime = time_;
    metrics.totalBusyCycles = 0;
    metrics.totalMemoryReferences = memory_.references();
    metrics.totalPageFaults = memory_.pageFaults();
    double waiting = 0.0;
    double turnaround = 0.0;
    for (const auto& process : processes_) {
        metrics.totalBusyCycles += process.cpuCycles;
        waiting += static_cast<double>(process.waitingTime);
        turnaround += static_cast<double>(process.completionTime);
    }
    if (!processes_.empty()) {
        metrics.averageWaitingTime = waiting / static_cast<double>(processes_.size());
        metrics.averageTurnaroundTime = turnaround / static_cast<double>(processes_.size());
    }
    if (time_ > 0) {
        metrics.averageCpuUtilization = 100.0 * static_cast<double>(metrics.totalBusyCycles) /
            (static_cast<double>(config_.cores) * static_cast<double>(time_));
        metrics.throughput = static_cast<double>(processes_.size()) / static_cast<double>(time_);
    }

    // Com chegada de todos os processos em t=0, espera = turnaround - tempo de CPU.
    for (auto& process : processes_) {
        process.waitingTime = process.completionTime >= process.cpuCycles
            ? process.completionTime - process.cpuCycles : 0;
    }
    waiting = 0.0;
    for (const auto& process : processes_) waiting += static_cast<double>(process.waitingTime);
    if (!processes_.empty()) metrics.averageWaitingTime = waiting / static_cast<double>(processes_.size());

    writeResults(metrics);
    return metrics;
}

void Simulator::writeResults(const RunMetrics& metrics) const {
    std::filesystem::create_directories(config_.outputDirectory);
    {
        std::ofstream out(config_.outputDirectory / "metrics.csv");
        out << "cores,mode,scheduler,quantum,replacement,physical_memory_words,page_words,jobs,elapsed_time,average_waiting_time,average_turnaround_time,cpu_utilization_percent,throughput,total_busy_cycles,memory_references,page_faults\n";
        out << config_.cores << ',' << toString(config_.mode) << ',' << toString(config_.scheduler) << ','
            << config_.quantum << ',' << memory_.policyName() << ',' << memory_.physicalWords() << ','
            << config_.pageWords << ',' << processes_.size() << ',' << metrics.elapsedTime << ','
            << std::fixed << std::setprecision(4) << metrics.averageWaitingTime << ','
            << metrics.averageTurnaroundTime << ',' << metrics.averageCpuUtilization << ','
            << metrics.throughput << ',' << metrics.totalBusyCycles << ','
            << metrics.totalMemoryReferences << ',' << metrics.totalPageFaults << '\n';
    }
    {
        std::ofstream out(config_.outputDirectory / "process_metrics.csv");
        out << "pid,filename,priority,cpu_cycles,completion_time,waiting_time,turnaround_time,context_switches,page_faults,memory_references,pc,ir";
        for (std::size_t reg = 0; reg < REGISTER_COUNT; ++reg) out << ",R" << reg;
        out << '\n';
        for (const auto& p : processes_) {
            const auto waiting = p.completionTime >= p.cpuCycles ? p.completionTime - p.cpuCycles : 0;
            out << p.pid << ',' << p.name << ',' << p.priority << ',' << p.cpuCycles << ','
                << p.completionTime << ',' << waiting << ',' << p.completionTime << ','
                << p.contextSwitches << ',' << p.pageFaults << ',' << p.memoryReferences << ','
                << p.pc << ',' << p.ir;
            for (const auto regValue : p.registers) out << ',' << regValue;
            out << '\n';
        }
    }
    {
        std::ofstream out(config_.outputDirectory / "core_metrics.csv");
        out << "core_id,busy_cycles,dispatches,context_switches,efficiency_percent\n";
        for (const auto& core : cores_) {
            const double efficiency = metrics.elapsedTime > 0
                ? 100.0 * static_cast<double>(core.stats.busyCycles) / static_cast<double>(metrics.elapsedTime) : 0.0;
            out << core.id << ',' << core.stats.busyCycles << ',' << core.stats.dispatches << ','
                << core.stats.contextSwitches << ',' << std::fixed << std::setprecision(4) << efficiency << '\n';
        }
    }
    {
        std::ofstream out(config_.outputDirectory / "events.log");
        for (const auto& event : events_) out << event << '\n';
    }
}
