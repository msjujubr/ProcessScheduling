#pragma once

#include "model.hpp"
#include <filesystem>
#include <vector>

class ProgramLoader {
public:
    static std::vector<Program> loadDirectory(const std::filesystem::path& directory);
    static Program loadFile(const std::filesystem::path& file);
};
