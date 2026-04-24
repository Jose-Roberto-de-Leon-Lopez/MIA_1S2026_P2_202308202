#pragma once
#include <string>
#include <fstream>

namespace Utilities {
    bool        CreateFile(const std::string& path);
    std::fstream OpenFile (const std::string& path);
}
