#include "program_loader.hpp"
#include "simulator.hpp"

#include <filesystem>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void printHelp(const char* program) {
    std::cout << "Uso: " << program << " [opções]\n\n"
              << "  --workload-dir DIR       Diretório com o lote inicial de arquivos .txt (default: tests)\n"
              << "  --cores N                Quantidade de núcleos (default: 4)\n"
              << "  --mode MODO              preemptive ou nonpreemptive (default: preemptive)\n"
              << "  --scheduler POLITICA     fcfs, sjn, rr ou priority (default: rr)\n"
              << "  --quantum N              Quantum em instruções por processo/núcleo (default: 4)\n"
              << "  --memory-words N         Palavras na RAM física unificada (default: 256)\n"
              << "  --page-words N           Palavras por bloco/página (default: 16)\n"
              << "  --replacement POLITICA   fifo ou lru (default: lru)\n"
              << "  --output-dir DIR         Diretório dos CSVs e logs (default: results)\n"
              << "  --help                   Exibe esta ajuda\n\n"
              << "Os arquivos do lote são carregados antes do início da simulação.\n";
}

std::string requireValue(int& index, int argc, char* argv[]) {
    if (index + 1 >= argc) throw std::invalid_argument("Valor ausente após " + std::string(argv[index]));
    return argv[++index];
}
}

int main(int argc, char* argv[]) {
    try {
        SimulationConfig config;
        std::filesystem::path workloadDirectory = "tests";
        for (int i = 1; i < argc; ++i) {
            const std::string option = argv[i];
            if (option == "--help" || option == "-h") { printHelp(argv[0]); return 0; }
            if (option == "--workload-dir") workloadDirectory = requireValue(i, argc, argv);
            else if (option == "--cores") config.cores = std::stoi(requireValue(i, argc, argv));
            else if (option == "--mode") config.mode = parseMode(requireValue(i, argc, argv));
            else if (option == "--scheduler") config.scheduler = parseScheduler(requireValue(i, argc, argv));
            else if (option == "--quantum") config.quantum = std::stoull(requireValue(i, argc, argv));
            else if (option == "--memory-words") config.physicalMemoryWords = std::stoull(requireValue(i, argc, argv));
            else if (option == "--page-words") config.pageWords = std::stoull(requireValue(i, argc, argv));
            else if (option == "--replacement") {
                const auto value = requireValue(i, argc, argv);
                if (value == "fifo") config.replacement = ReplacementPolicy::FIFO;
                else if (value == "lru") config.replacement = ReplacementPolicy::LRU;
                else throw std::invalid_argument("Substituição inválida: use fifo ou lru.");
            }
            else if (option == "--output-dir") config.outputDirectory = requireValue(i, argc, argv);
            else throw std::invalid_argument("Opção desconhecida: " + option);
        }

        const auto programs = ProgramLoader::loadDirectory(workloadDirectory);
        std::vector<Process> processes;
        processes.reserve(programs.size());
        for (const auto& program : programs) {
            Process process;
            process.name = program.filename;
            process.priority = program.priority;
            process.instructions = program.instructions;
            processes.push_back(std::move(process));
        }
        // Preserva a seção .data carregada do disco no espaço virtual de cada processo.
        for (std::size_t i = 0; i < programs.size(); ++i) {
            for (const auto& item : programs[i].initialData) {
                const auto address = static_cast<std::uint16_t>(USER_BASE + item.first);
                processes[i].backingPages[static_cast<std::uint16_t>(address / config.pageWords)].words[address % config.pageWords] = item.second;
            }
        }

        std::cout << "=== SIMULADOR MULTICORE RISC 16-BITS ===\n"
                  << "Lote inicial: " << programs.size() << " programa(s) em " << workloadDirectory << "\n"
                  << "Núcleos: " << config.cores << " | Modo: " << toString(config.mode)
                  << " | Escalonador: " << toString(config.scheduler) << "\n"
                  << "Quantum: " << config.quantum << " | RAM física: " << config.physicalMemoryWords
                  << " palavras | Página: " << config.pageWords << " palavras | Substituição: "
                  << (config.replacement == ReplacementPolicy::FIFO ? "FIFO" : "LRU") << "\n"
                  << "Endereço virtual: 16 bits = 12 bits de página + 4 bits de deslocamento\n\n";

        Simulator simulator(std::move(processes), config);
        const RunMetrics metrics = simulator.run();
        std::cout << std::fixed << std::setprecision(3)
                  << "Tempo global: " << metrics.elapsedTime << " ciclos\n"
                  << "Espera média: " << metrics.averageWaitingTime << " ciclos\n"
                  << "Retorno médio (turnaround): " << metrics.averageTurnaroundTime << " ciclos\n"
                  << "Utilização média da CPU: " << metrics.averageCpuUtilization << "%\n"
                  << "Throughput: " << metrics.throughput << " processos/ciclo\n"
                  << "Referências à memória: " << metrics.totalMemoryReferences
                  << " | Page faults: " << metrics.totalPageFaults << "\n"
                  << "Resultados salvos em: " << config.outputDirectory << "\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Erro: " << error.what() << '\n';
        return 1;
    }
}
