#include "../../include/commands/Rmdisk.h"
#include <filesystem>
#include <fstream>

std::string cmdRmdisk(const std::string& path) {

    if (path.empty())
        return "Error: -path es obligatorio";

    if (!std::filesystem::exists(path))
        return "Error: el disco no existe en " + path;

    // Eliminar el archivo
    std::error_code ec;
    std::filesystem::remove(path, ec);

    if (ec)
        return "Error: no se pudo eliminar " + path + " — " + ec.message();

    return "RMDISK: disco eliminado -> " + path;
}
