#include <cstring>
#include "../../include/commands/Chgrp.h"
#include "../../include/SessionManager.h"
#include "../../include/MountedList.h"
#include "../../include/Utilities.h"
#include "../../include/Ext2Helper.h"
#include "../../include/UsersHelper.h"

std::string cmdChgrp(const std::string& user, const std::string& grp) {
    if (!SessionManager::isActive()) return "Error: debe iniciar sesion primero";
    if (!SessionManager::isRoot())   return "Error: solo root puede ejecutar CHGRP";
    if (user.empty()) return "Error: -user es obligatorio";
    if (grp.empty())  return "Error: -grp es obligatorio";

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

    if (!UsersHelper::findGroup(table, grp)) {
        file.close();
        return "Error: el grupo '" + grp + "' no existe o esta eliminado";
    }

    bool found = false;
    for (int i = 0; i < table.count; i++) {
        UserEntry& e = table.entries[i];
        if (e.type == 'U' && e.id != 0 &&
            user == e.name) {
            std::memset(e.group, 0, UE_GROUP_LEN);
            std::strncpy(e.group, grp.c_str(), UE_GROUP_LEN - 1);
            found = true;
            break;
        }
    }
    if (!found) {
        file.close();
        return "Error: usuario '" + user + "' no existe";
    }

    UsersHelper::writeUsersFile(file, sb, partStart,
                                UsersHelper::serializeUsers(table));
    file.close();
    return "CHGRP: usuario '" + user + "' movido al grupo '" + grp + "'";
}
