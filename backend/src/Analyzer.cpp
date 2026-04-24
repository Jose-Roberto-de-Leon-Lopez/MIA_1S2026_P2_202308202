#include "../include/Analyzer.h"
#include "../include/commands/Mkdisk.h"
#include "../include/commands/Rmdisk.h"
#include "../include/commands/Fdisk.h"
#include "../include/commands/Mount.h"
#include "../include/commands/Mkfs.h"
#include "../include/commands/Login.h"
#include "../include/commands/Logout.h"
#include "../include/commands/Cat.h"
#include "../include/commands/Mkgrp.h"
#include "../include/commands/Rmgrp.h"
#include "../include/commands/Mkusr.h"
#include "../include/commands/Rmusr.h"
#include "../include/commands/Chgrp.h"
#include "../include/commands/Mkdir.h"
#include "../include/commands/Mkfile.h"
#include "../include/reports/MbrReport.h"
#include "../include/reports/DiskReport.h"
#include "../include/reports/SbReport.h"
#include "../include/reports/InodeReport.h"
#include "../include/reports/BlockReport.h"
#include "../include/reports/BmInodeReport.h"
#include "../include/reports/BmBlockReport.h"
#include "../include/reports/TreeReport.h"
#include "../include/reports/FileReport.h"
#include "../include/reports/LsReport.h"
#include "../include/MountedList.h"
#include <sstream>
#include <regex>
#include <map>
#include <algorithm>

namespace Analyzer {

static std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), ::tolower);
    return s;
}

static bool keepCase(const std::string& key) {
    if (key == "user" || key == "pass"
        || key == "path" || key == "name"
        || key == "id"   || key == "cont"
        || key == "path_file_ls" || key == "grp")
        return true;
    // Rutas de archivos en CAT (-file1 a -file10)
    if (key.size() >= 5 && key.substr(0,4) == "file") {
        for (size_t i = 4; i < key.size(); i++)
            if (!isdigit((unsigned char)key[i])) return false;
        return true;
    }
    return false;
}

static void parseParams(const std::string& input,
                        std::map<std::string, std::string>& params,
                        std::map<std::string, bool>& flags)
{
    std::regex reQuoted("-([\\w]+)=\"([^\"]+)\"");
    std::regex rePlain ("-([\\w]+)=([^\\s\"]+)");
    std::regex reFlag  ("-([a-zA-Z_]+)(?=[\\s]|$)");
    std::sregex_iterator end;

    for (std::sregex_iterator it(input.begin(), input.end(), reQuoted);
         it != end; ++it) {
        std::string key = toLower((*it)[1].str());
        std::string val = (*it)[2].str();
        if (!keepCase(key)) val = toLower(val);
        params[key] = val;
    }
    for (std::sregex_iterator it(input.begin(), input.end(), rePlain);
         it != end; ++it) {
        std::string key = toLower((*it)[1].str());
        if (params.count(key)) continue;
        std::string val = (*it)[2].str();
        if (!keepCase(key)) val = toLower(val);
        params[key] = val;
    }
    for (std::sregex_iterator it(input.begin(), input.end(), reFlag);
         it != end; ++it) {
        std::string key = toLower((*it)[1].str());
        if (!params.count(key)) flags[key] = true;
    }
}

static std::string get(const std::map<std::string,std::string>& p,
                       const std::string& key,
                       const std::string& def = "") {
    auto it = p.find(key);
    return it != p.end() ? it->second : def;
}

std::string Analyze(const std::string& input) {
    if (input.empty()) return "";
    size_t start = input.find_first_not_of(" \t");
    if (start == std::string::npos) return "";
    std::string line = input.substr(start);
    if (line[0] == '#') return line;

    std::istringstream iss(line);
    std::string command;
    iss >> command;
    command = toLower(command);

    std::map<std::string, std::string> params;
    std::map<std::string, bool>        flags;
    parseParams(line, params, flags);

    if (command == "ping") return "pong";

    // ---- Fase 1 ----
    if (command == "mkdisk") {
        // Validar que no haya parametros desconocidos
        for (auto& kv : params) {
            if (kv.first != "size" && kv.first != "fit" &&
                kv.first != "unit" && kv.first != "path")
                return "Error: parametro desconocido -> -" + kv.first;
        }
        if (!params.count("size")) return "Error: falta -size";
        if (!params.count("path")) return "Error: falta -path";
        int size = 0;
        try { size = std::stoi(params["size"]); }
        catch (...) { return "Error: -size debe ser un numero"; }
        return cmdMkdisk(size, get(params,"fit","ff"),
                         get(params,"unit","m"), get(params,"path"));
    }
    if (command == "rmdisk") {
        if (!params.count("path")) return "Error: falta -path";
        return cmdRmdisk(get(params,"path"));
    }
    if (command == "fdisk") {
        if (!params.count("size")) return "Error: falta -size";
        if (!params.count("path")) return "Error: falta -path";
        if (!params.count("name")) return "Error: falta -name";
        int size = 0;
        try { size = std::stoi(params["size"]); }
        catch (...) { return "Error: -size debe ser un numero"; }
        return cmdFdisk(size, get(params,"unit","k"), get(params,"path"),
                        get(params,"type","p"), get(params,"fit","wf"),
                        get(params,"name"));
    }
    if (command == "mount") {
        if (!params.count("path")) return "Error: falta -path";
        if (!params.count("name")) return "Error: falta -name";
        return cmdMount(get(params,"path"), get(params,"name"));
    }
    if (command == "mounted") return cmdMounted();

    // ---- Fase 2 ----
    if (command == "mkfs") {
        if (!params.count("id")) return "Error: falta -id";
        return cmdMkfs(get(params,"id"), get(params,"type","full"));
    }
    if (command == "login") {
        if (!params.count("user")) return "Error: falta -user";
        if (!params.count("pass")) return "Error: falta -pass";
        if (!params.count("id"))   return "Error: falta -id";
        return cmdLogin(get(params,"user"), get(params,"pass"), get(params,"id"));
    }
    if (command == "logout") return cmdLogout();

    // CAT: recolectar archivos sin std::vector
    if (command == "cat") {
        // Maximo 10 archivos segun el enunciado (-file1 a -file10)
        static const int CAT_MAX = 10;
        std::string catFiles[CAT_MAX];
        int catCount = 0;
        for (int i = 1; i <= CAT_MAX; i++) {
            std::string key = "file" + std::to_string(i);
            if (params.count(key)) {
                catFiles[catCount++] = params[key];
            }
        }
        if (catCount == 0) return "Error: falta -file1";
        // Convertir a vector solo para la firma de cmdCat (que ya existe)
        std::vector<std::string> files(catFiles, catFiles + catCount);
        return cmdCat(files);
    }

    if (command == "mkgrp") {
        if (!params.count("name")) return "Error: falta -name";
        return cmdMkgrp(get(params,"name"));
    }
    if (command == "rmgrp") {
        if (!params.count("name")) return "Error: falta -name";
        return cmdRmgrp(get(params,"name"));
    }
    if (command == "mkusr") {
        if (!params.count("user")) return "Error: falta -user";
        if (!params.count("pass")) return "Error: falta -pass";
        if (!params.count("grp"))  return "Error: falta -grp";
        return cmdMkusr(get(params,"user"), get(params,"pass"), get(params,"grp"));
    }
    if (command == "rmusr") {
        if (!params.count("user")) return "Error: falta -user";
        return cmdRmusr(get(params,"user"));
    }
    if (command == "chgrp") {
        if (!params.count("user")) return "Error: falta -user";
        if (!params.count("grp"))  return "Error: falta -grp";
        return cmdChgrp(get(params,"user"), get(params,"grp"));
    }

    // ---- Fase 3 ----
    if (command == "mkdir") {
        if (!params.count("path")) return "Error: falta -path";
        bool p = flags.count("p") > 0;
        return cmdMkdir(get(params,"path"), p);
    }
    if (command == "mkfile") {
        if (!params.count("path")) return "Error: falta -path";
        bool r = flags.count("r") > 0;
        int size = 0;
        if (params.count("size")) {
            try { size = std::stoi(params["size"]); }
            catch (...) { return "Error: -size debe ser un numero"; }
        }
        return cmdMkfile(get(params,"path"), r, size, get(params,"cont"));
    }

    // ---- REP ----
    if (command == "rep") {
        if (!params.count("name")) return "Error: falta -name";
        if (!params.count("path")) return "Error: falta -path";
        std::string repName    = toLower(get(params,"name"));
        std::string repPath    = get(params,"path");
        std::string diskId     = get(params,"id");
        std::string pathFileLs = get(params,"path_file_ls");

        // Reportes que solo necesitan el disco (mbr, disk)
        if (repName == "mbr" || repName == "disk") {
            if (diskId.empty()) return "Error: falta -id";
            // Nueva API MountedList: pasar c_str()
            const MountedPartition* mp = MountedList::findById(diskId.c_str());
            if (!mp) return "Error: no hay particion montada con ID " + diskId;
            if (repName == "mbr")  return reportMbr (mp->path, repPath);
            if (repName == "disk") return reportDisk(mp->path, repPath);
        }

        // Reportes EXT2
        if (diskId.empty()) return "Error: falta -id";
        const MountedPartition* mp = MountedList::findById(diskId.c_str());
        if (!mp) return "Error: no hay particion montada con ID " + diskId;

        if (repName == "sb")       return reportSb      (mp->path, repPath, diskId);
        if (repName == "inode")    return reportInode   (mp->path, repPath, diskId);
        if (repName == "block")    return reportBlock   (mp->path, repPath, diskId);
        if (repName == "bm_inode") return reportBmInode (mp->path, repPath, diskId);
        if (repName == "bm_block" || repName == "bm_bloc") return reportBmBlock (mp->path, repPath, diskId);
        if (repName == "tree")     return reportTree    (mp->path, repPath, diskId);
        if (repName == "file")     return reportFile    (mp->path, repPath, pathFileLs, diskId);
        if (repName == "ls")       return reportLs      (mp->path, repPath, pathFileLs, diskId);

        return "Error: reporte desconocido -> " + repName;
    }

    return "Error: comando no reconocido -> " + command;
}

} // namespace Analyzer