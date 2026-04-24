#pragma once
#include <string>
std::string cmdFdisk(int size, const std::string& unit,
                     const std::string& path, const std::string& type,
                     const std::string& fit,  const std::string& name);
