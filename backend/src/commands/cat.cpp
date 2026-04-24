#include "../../include/commands/Cat.h"
#include "../../include/SessionManager.h"
#include "../../include/MountedList.h"
#include "../../include/Utilities.h"
#include "../../include/Ext2Helper.h"
#include "../../include/Structs.h"
#include <cstring>
#include <string>

// Verifica si el usuario actual tiene permiso de lectura sobre el inodo
static bool canRead(const Inode& inode) {
    if (SessionManager::isRoot()) return true;

    char perm[4] = {0};
    std::strncpy(perm, inode.i_perm, 3);

    int u = perm[0] - '0';
    int g = perm[1] - '0';
    int o = perm[2] - '0';

    if (inode.i_uid == SessionManager::current.uid) return (u & 4) != 0;
    if (inode.i_gid == SessionManager::current.gid) return (g & 4) != 0;
    return (o & 4) != 0;
}

std::string cmdCat(const std::vector<std::string>& files) {
    if (!SessionManager::isActive())
        return "Error: debe iniciar sesion primero";
    if (files.empty())
        return "Error: debe especificar al menos un archivo (-file1=ruta)";

    // Obtener particion de la sesion activa (nueva API: char*)
    const MountedPartition* mp =
        MountedList::findById(SessionManager::current.id.c_str());
    if (!mp) return "Error: particion de sesion no encontrada";

    auto file = Utilities::OpenFile(mp->path);
    if (!file.is_open())
        return std::string("Error: no se pudo abrir ") + mp->path;

    MBR mbr{};
    file.seekg(0);
    file.read(reinterpret_cast<char*>(&mbr), sizeof(MBR));

    int32_t partStart = -1;
    for (int i = 0; i < 4; i++) {
        char idBuf[5] = {0};
        std::strncpy(idBuf, mbr.mbr_partitions[i].part_id, 4);
        if (SessionManager::current.id == idBuf) {
            partStart = mbr.mbr_partitions[i].part_start;
            break;
        }
    }
    if (partStart == -1) { file.close(); return "Error: particion no encontrada"; }

    SuperBlock sb = Ext2Helper::readSuperBlock(file, partStart);

    std::string result;
    for (const auto& path : files) {
        int32_t inodeIdx = Ext2Helper::resolvePath(file, sb, path);
        if (inodeIdx == -1) {
            result += "Error: archivo no encontrado: " + path + "\n";
            continue;
        }
        Inode inode = Ext2Helper::readInode(file, sb, inodeIdx);
        if (inode.i_type != '1') {
            result += "Error: " + path + " no es un archivo\n";
            continue;
        }
        if (!canRead(inode)) {
            result += "Error: sin permiso de lectura: " + path + "\n";
            continue;
        }
        result += Ext2Helper::readFileContent(file, sb, inode);
        result += "\n";
    }

    file.close();

    // Quitar ultimo salto de linea sobrante
    if (!result.empty() && result.back() == '\n')
        result.pop_back();

    return result.empty() ? "Error: no se pudo leer ningun archivo" : result;
}
