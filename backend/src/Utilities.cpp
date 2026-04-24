#include "../include/Utilities.h"
#include <filesystem>

namespace Utilities {

bool CreateFile(const std::string& path) {
    std::filesystem::path p(path);
    if (p.has_parent_path())
        std::filesystem::create_directories(p.parent_path());
    std::ofstream f(path, std::ios::binary | std::ios::app);
    return f.good();
}

std::fstream OpenFile(const std::string& path) {
    return std::fstream(path, std::ios::in | std::ios::out | std::ios::binary);
}

} // namespace Utilities
