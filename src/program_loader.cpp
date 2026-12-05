#include "program_loader.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>

namespace {
std::string trim(const std::string& value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

std::uint16_t parseHex(const std::string& token, const std::string& context) {
    std::string value = token;
    if (value.rfind("0x", 0) == 0 || value.rfind("0X", 0) == 0) value = value.substr(2);
    if (value.empty()) throw std::runtime_error("Valor hexadecimal vazio em " + context);
    unsigned long parsed = 0;
    try {
        std::size_t used = 0;
        parsed = std::stoul(value, &used, 16);
        if (used != value.size() || parsed > 0xFFFFUL) throw std::runtime_error("fora do intervalo de 16 bits");
    } catch (const std::exception&) {
        throw std::runtime_error("Valor hexadecimal invalido '" + token + "' em " + context);
    }
    return static_cast<std::uint16_t>(parsed);
}
}

Program ProgramLoader::loadFile(const std::filesystem::path& file) {
    std::ifstream input(file);
    if (!input) throw std::runtime_error("Nao foi possivel abrir o programa: " + file.string());

    Program program;
    program.filename = file.filename().string();
    bool readingData = false;
    std::string line;
    std::size_t lineNumber = 0;

    while (std::getline(input, line)) {
        ++lineNumber;
        std::size_t comment = line.find_first_of(";#");
        const auto slashComment = line.find("//");
        if (slashComment != std::string::npos && (comment == std::string::npos || slashComment < comment))
            comment = slashComment;
        if (comment != std::string::npos) line.erase(comment);
        line = trim(line);
        if (line.empty()) continue;
        if (line == ".data" || line == ".DATA") {
            readingData = true;
            continue;
        }
        if (line == ".text" || line == ".TEXT") {
            readingData = false;
            continue;
        }

        std::istringstream row(line);
        std::vector<std::string> tokens;
        std::string token;
        while (row >> token) tokens.push_back(token);
        const std::string context = file.string() + ":" + std::to_string(lineNumber);

        if (!readingData) {
            for (const auto& item : tokens) program.instructions.push_back(parseHex(item, context));
        } else {
            if (tokens.size() != 2) throw std::runtime_error("Secao .data exige pares <endereco> <valor> em " + context);
            const auto address = parseHex(tokens[0], context);
            const auto value = parseHex(tokens[1], context);
            if (address > 0x00FF) throw std::runtime_error("Endereco .data deve caber no campo de 8 bits de LOAD/STORE em " + context);
            if (!program.initialData.emplace(address, value).second)
                throw std::runtime_error("Endereco de dados duplicado em " + context);
        }
    }

    if (program.instructions.empty()) throw std::runtime_error("Programa sem instrucões: " + file.string());
    if (program.instructions.size() > (0x10000u - USER_BASE)) throw std::runtime_error("Programa excede o espaco virtual de 16 bits a partir de 0x0200: " + file.string());
    for (std::size_t address = 0; address < program.instructions.size(); ++address) {
        if (program.initialData.count(static_cast<std::uint16_t>(address)))
            throw std::runtime_error("Codigo e dados sobrepostos no endereco " + std::to_string(address) + " de " + file.string());
    }
    return program;
}

std::vector<Program> ProgramLoader::loadDirectory(const std::filesystem::path& directory) {
    if (!std::filesystem::exists(directory) || !std::filesystem::is_directory(directory))
        throw std::runtime_error("Diretorio de programas inexistente: " + directory.string());

    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        if (entry.is_regular_file() && entry.path().extension() == ".txt") files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    if (files.empty()) throw std::runtime_error("Nenhum arquivo .txt encontrado em " + directory.string());

    std::map<std::string, int> priorities;
    const auto priorityFile = directory / "priorities.csv";
    if (std::filesystem::exists(priorityFile)) {
        std::ifstream input(priorityFile);
        std::string line;
        bool first = true;
        while (std::getline(input, line)) {
            if (trim(line).empty()) continue;
            if (first && line.find("filename") != std::string::npos) { first = false; continue; }
            first = false;
            const auto comma = line.find(',');
            if (comma == std::string::npos) throw std::runtime_error("Linha invalida em priorities.csv: " + line);
            const auto name = trim(line.substr(0, comma));
            const auto value = trim(line.substr(comma + 1));
            priorities[name] = std::stoi(value);
        }
    }

    std::vector<Program> programs;
    for (const auto& file : files) {
        Program program = loadFile(file);
        const auto it = priorities.find(program.filename);
        if (it != priorities.end()) program.priority = it->second;
        else program.priority = 0;
        programs.push_back(std::move(program));
    }
    return programs;
}
