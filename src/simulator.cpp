#include "simulator.hpp"

#include "../include/cpu/memory_bus.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace {
class ProcessMemoryBus final : public MemoryBus {
public:
    ProcessMemoryBus(MemoryManager& manager, Process& process)
        : manager_(manager), process_(process) {}

    std::uint16_t read(std::uint16_t address) override {
        return manager_.read(process_, address);
    }

    void write(std::uint16_t address, std::uint16_t value) override {
        manager_.write(process_, address, value);
    }

private:
    MemoryManager& manager_;
    Process& process_;
};

std::uint64_t estimateCpuCycles(const std::vector<Word>& instructions) {
    // No trabalho anterior, fetch consome um ciclo de RAM. LOAD e STORE
    // realizam mais um acesso de dados, portanto custam dois ciclos.
    std::uint64_t estimate = 0;
    for (const Word instruction : instructions) {
        const auto opcode = static_cast<unsigned>((instruction >> 12) & 0xF);
        estimate += 1;
        if (opcode == OP_LOAD || opcode == OP_STORE) ++estimate;
    }
    return std::max<std::uint64_t>(1, estimate);
}
}

Simulator::Simulator(std::vector<Process> processes, SimulationConfig config)
    : processes_(std::move(processes)), config_(std::move(config)),
      memory_(processes_, config_.physicalMemoryWords, config_.pageWords, config_.replacement),
      scheduler_(config_.scheduler, config_.mode) {
    if (config_.cores < 1) throw std::invalid_argument("A quantidade de nucleos deve ser positiva.");
    if (config_.quantum < 1) throw std::invalid_argument("O quantum deve ser positivo.");
    if (processes_.empty()) throw std::invalid_argument("O lote inicial esta vazio.");
    if (config_.pageWords != PAGE_WORDS)
        throw std::invalid_argument("O OperationalSystem usa blocos de 16 palavras (4 bits de deslocamento).");

    cores_.resize(static_cast<std::size_t>(config_.cores));
    for (std::size_t i = 0; i < cores_.size(); ++i) {
        cores_[i].id = static_cast<int>(i);
        cores_[i].stats.coreId = static_cast<int>(i);
    }

    for (std::size_t i = 0; i < processes_.size(); ++i) {
        auto& process = processes_[i];
        process.pid = static_cast<int>(i);
        process.context = CPUContext{};
        process.context.PC = USER_BASE;
        process.pageTable.assign(1u << (VIRTUAL_ADDRESS_BITS - PAGE_OFFSET_BITS), -1);
        process.estimatedCpuCycles = estimateCpuCycles(process.instructions);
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
        const auto readyIt = std::find(readyQueue_.begin(), readyQueue_.end(), selected);
        if (readyIt == readyQueue_.end())
            throw std::logic_error("O escalonador selecionou um processo ausente da fila de prontos.");
        readyQueue_.erase(readyIt);

        Process& process = processes_.at(static_cast<std::size_t>(selected));
        process.state = ProcessState::Running;

        const bool switched = core.lastProcessIndex != -1 &&
            (core.lastProcessIndex != selected || core.contextSwitchPending);
        if (switched) {
            ++core.stats.contextSwitches;
            logEvent("troca de contexto: CORE" + std::to_string(core.id) +
                     " -> PID " + std::to_string(selected));
        }
        if (process.hasExecuted) ++process.contextSwitches;

        // Restaura PC, IR e R0..R7 a partir do PCB do processo escolhido.
        // O reset tambem limpa a flag HALT residual do processo anterior.
        core.cpu.restoreContext(process.context);
        core.processIndex = selected;
        core.quantumUsed = 0;
        core.instructionCyclesRemaining = 0;
        core.lastProcessIndex = selected;
        core.contextSwitchPending = false;
        ++core.stats.dispatches;

        logEvent("dispatch: CORE" + std::to_string(core.id) + " executa PID " +
                 std::to_string(selected) + " (" + process.name + ")");
    }
}

std::uint64_t Simulator::executeInstruction(Core& core, Process& process) {
    ProcessMemoryBus bus(memory_, process);
    const std::uint64_t referencesBefore = memory_.references();

    if (core.cpu.getRegisterBank().getPC() < USER_BASE)
        throw std::runtime_error("PC tentou acessar a area reservada do sistema.");

    core.cpu.step(bus);
    process.context = core.cpu.getRegisterBank().getContext();
    process.hasExecuted = true;

    // O modelo de ciclos segue o OperationalSystem: uma busca de instrucao
    // custa um acesso a RAM; LOAD/STORE acrescentam um acesso de dados.
    const std::uint64_t cost = memory_.references() - referencesBefore;
    if (cost == 0)
        throw std::logic_error("Uma instrucao valida deve realizar ao menos a busca na memoria.");
    return cost;
}

RunMetrics Simulator::run() {
    std::size_t finished = 0;

    while (finished < processes_.size()) {
        dispatchIdleCores();
        bool anyRunning = false;

        for (auto& core : cores_) {
            if (core.processIndex == -1) continue;
            anyRunning = true;
            Process& process = processes_.at(static_cast<std::size_t>(core.processIndex));

            // A UC conclui a instrucao atomicamente; o nucleo permanece ocupado
            // pelo numero de ciclos de memoria consumidos por essa instrucao.
            if (core.instructionCyclesRemaining == 0) {
                try {
                    core.instructionCyclesRemaining = executeInstruction(core, process);
                } catch (const std::exception& error) {
                    throw std::runtime_error("Falha ao executar PID " + std::to_string(process.pid) +
                                             " (" + process.name + "): " + error.what());
                }
            }

            --core.instructionCyclesRemaining;
            ++process.cpuCycles;
            ++core.stats.busyCycles;
            ++core.quantumUsed;

            // Preempcao ocorre somente na fronteira entre instrucoes, nunca no
            // meio de uma operacao LOAD/STORE que consome dois ciclos.
            if (core.instructionCyclesRemaining == 0) {
                process.context = core.cpu.getRegisterBank().getContext();

                if (core.cpu.isHalted()) {
                    process.state = ProcessState::Finished;
                    process.completionTime = time_ + 1;
                    logEvent("finalizacao: PID " + std::to_string(process.pid) +
                             " no CORE" + std::to_string(core.id));
                    ++finished;
                    core.processIndex = -1;
                    core.quantumUsed = 0;
                    core.contextSwitchPending = false;
                } else if (config_.mode == ExecutionMode::PREEMPTIVE &&
                           core.quantumUsed >= config_.quantum) {
                    process.state = ProcessState::Ready;
                    process.readyOrder = enqueueCounter_++;
                    readyQueue_.push_back(core.processIndex);
                    logEvent("preempcao: PID " + std::to_string(process.pid) +
                             " apos quantum de " + std::to_string(config_.quantum) + " ciclos");
                    core.processIndex = -1;
                    core.quantumUsed = 0;
                    core.contextSwitchPending = true;
                }
            }
        }

        if (!anyRunning && readyQueue_.empty() && finished < processes_.size())
            throw std::logic_error("Deadlock: existem processos pendentes, mas nenhum nucleo ocupado ou processo pronto.");

        ++time_;
    }

    RunMetrics metrics;
    metrics.elapsedTime = time_;
    metrics.totalMemoryReferences = memory_.references();
    metrics.totalPageFaults = memory_.pageFaults();

    double totalWaiting = 0.0;
    double totalTurnaround = 0.0;
    for (auto& process : processes_) {
        // Todos os processos chegam em t=0 e o custo da troca de contexto e considerado nulo
        // espera = retorno - ciclos de CPU.
        process.waitingTime = process.completionTime >= process.cpuCycles
            ? process.completionTime - process.cpuCycles : 0;
        metrics.totalBusyCycles += process.cpuCycles;
        totalWaiting += static_cast<double>(process.waitingTime);
        totalTurnaround += static_cast<double>(process.completionTime);
    }

    if (!processes_.empty()) {
        metrics.averageWaitingTime = totalWaiting / static_cast<double>(processes_.size());
        metrics.averageTurnaroundTime = totalTurnaround / static_cast<double>(processes_.size());
    }
    if (time_ > 0) {
        metrics.averageCpuUtilization = 100.0 * static_cast<double>(metrics.totalBusyCycles) /
            (static_cast<double>(config_.cores) * static_cast<double>(time_));
        metrics.throughput = static_cast<double>(processes_.size()) / static_cast<double>(time_);
    }

    writeResults(metrics);
    return metrics;
}

void Simulator::writeResults(const RunMetrics& metrics) const {
    std::filesystem::create_directories(config_.outputDirectory);

    {
        std::ofstream out(config_.outputDirectory / "metrics.csv");
        out << "cores,mode,scheduler,quantum_cycles,replacement,physical_memory_words,page_words,jobs,elapsed_time,average_waiting_time,average_turnaround_time,cpu_utilization_percent,throughput,total_busy_cycles,memory_references,page_faults\n";
        out << config_.cores << ',' << toString(config_.mode) << ',' << toString(config_.scheduler) << ','
            << config_.quantum << ',' << memory_.policyName() << ',' << memory_.physicalWords() << ','
            << config_.pageWords << ',' << processes_.size() << ',' << metrics.elapsedTime << ','
            << std::fixed << std::setprecision(4) << metrics.averageWaitingTime << ','
            << metrics.averageTurnaroundTime << ',' << metrics.averageCpuUtilization << ','
            << metrics.throughput << ',' << metrics.totalBusyCycles << ','
            << metrics.totalMemoryReferences << ',' << metrics.totalPageFaults << '\n';
        if (!out) throw std::runtime_error("Falha ao gravar metrics.csv.");
    }

    {
        std::ofstream out(config_.outputDirectory / "process_metrics.csv");
        out << "pid,filename,priority,cpu_cycles,completion_time,waiting_time,turnaround_time,context_switches,page_faults,memory_references,pc,ir";
        for (std::size_t reg = 0; reg < REGISTER_COUNT; ++reg) out << ",R" << reg;
        out << '\n';
        for (const auto& process : processes_) {
            out << process.pid << ',' << process.name << ',' << process.priority << ','
                << process.cpuCycles << ',' << process.completionTime << ','
                << process.waitingTime << ',' << process.completionTime << ','
                << process.contextSwitches << ',' << process.pageFaults << ','
                << process.memoryReferences << ',' << process.context.PC << ',' << process.context.IR;
            for (const auto value : process.context.R) out << ',' << value;
            out << '\n';
        }
        if (!out) throw std::runtime_error("Falha ao gravar process_metrics.csv.");
    }

    {
        std::ofstream out(config_.outputDirectory / "core_metrics.csv");
        out << "core_id,busy_cycles,dispatches,context_switches,efficiency_percent\n";
        for (const auto& core : cores_) {
            const double efficiency = metrics.elapsedTime > 0
                ? 100.0 * static_cast<double>(core.stats.busyCycles) /
                    static_cast<double>(metrics.elapsedTime) : 0.0;
            out << core.id << ',' << core.stats.busyCycles << ',' << core.stats.dispatches << ','
                << core.stats.contextSwitches << ',' << std::fixed << std::setprecision(4)
                << efficiency << '\n';
        }
        if (!out) throw std::runtime_error("Falha ao gravar core_metrics.csv.");
    }

    {
        std::ofstream out(config_.outputDirectory / "events.log");
        for (const auto& event : events_) out << event << '\n';
        if (!out) throw std::runtime_error("Falha ao gravar events.log.");
    }
}
