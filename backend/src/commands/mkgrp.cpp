#include <cstring>
#include "../../include/commands/Mkgrp.h"
#include "../../include/SessionManager.h"
#include "../../include/MountedList.h"
#include "../../include/Utilities.h"
#include "../../include/Ext2Helper.h"
#include "../../include/UsersHelper.h"

std::string cmdMkgrp(const std::string& name) {
    if (!SessionManager::isActive()) return "Error: debe iniciar sesion primero";
    if (!SessionManager::isRoot())   return "Error: solo root puede ejecutar MKGRP";
    if (name.empty())                return "Error: -name es obligatorio";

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

    SuperBlock sb      = Ext2Helper::readSuperBlock(file, partStart);
    std::string content = UsersHelper::readUsersFile(file, sb);

    UserTable table;
    UsersHelper::parseUsers(content, table);

    if (UsersHelper::findGroup(table, name)) {
        file.close();
        return "Error: el grupo '" + name + "' ya existe";
    }
    if (table.count >= MAX_USER_ENTRIES) {
        file.close();
        return "Error: se alcanzo el limite maximo de entradas en users.txt";
    }

    // Agregar nueva entrada de grupo
    UserEntry& e = table.entries[table.count];
    std::memset(&e, 0, sizeof(UserEntry));
    e.id   = UsersHelper::nextId(table);
    e.type = 'G';
    std::strncpy(e.name, name.c_str(), UE_NAME_LEN - 1);
    table.count++;

    std::string newContent = UsersHelper::serializeUsers(table);
    UsersHelper::writeUsersFile(file, sb, partStart, newContent);
    file.close();
    return "MKGRP: grupo '" + name + "' creado con ID " + std::to_string(e.id);
}
