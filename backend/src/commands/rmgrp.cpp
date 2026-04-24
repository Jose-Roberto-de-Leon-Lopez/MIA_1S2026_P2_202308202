#include <cstring>
#include "../../include/commands/Rmgrp.h"
#include "../../include/SessionManager.h"
#include "../../include/MountedList.h"
#include "../../include/Utilities.h"
#include "../../include/Ext2Helper.h"
#include "../../include/UsersHelper.h"

std::string cmdRmgrp(const std::string& name) {
    if (!SessionManager::isActive()) return "Error: debe iniciar sesion primero";
    if (!SessionManager::isRoot())   return "Error: solo root puede ejecutar RMGRP";
    if (name.empty())                return "Error: -name es obligatorio";
    if (name == "root")              return "Error: no se puede eliminar el grupo root";

    const MountedPartition* mp =
        MountedList::findById(SessionManager::current.id.c_str());
    if (!mp) return "Error: particion no encontrada";

    auto file = Utilities::OpenFile(mp->path);
    if (!file.is_open()) return std::string("Error: no se pudo abrir ") + mp->path;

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

    SuperBlock sb       = Ext2Helper::readSuperBlock(file, partStart);
    std::string content = UsersHelper::readUsersFile(file, sb);

    UserTable table;
    UsersHelper::parseUsers(content, table);

    bool found = false;
    for (int i = 0; i < table.count; i++) {
        UserEntry& e = table.entries[i];
        if (e.type == 'G' && e.id != 0 &&
            name == e.name) {
            e.id = 0;
            found = true;
            break;
        }
    }
    if (!found) {
        file.close();
        return "Error: grupo '" + name + "' no existe";
    }

    UsersHelper::writeUsersFile(file, sb, partStart,
                                UsersHelper::serializeUsers(table));
    file.close();
    return "RMGRP: grupo '" + name + "' eliminado";
}
