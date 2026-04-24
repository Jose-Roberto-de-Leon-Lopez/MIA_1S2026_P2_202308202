#include <cstring>
#include "../../include/commands/Mkusr.h"
#include "../../include/SessionManager.h"
#include "../../include/MountedList.h"
#include "../../include/Utilities.h"
#include "../../include/Ext2Helper.h"
#include "../../include/UsersHelper.h"

std::string cmdMkusr(const std::string& user, const std::string& pass,
                     const std::string& grp) {
    if (!SessionManager::isActive()) return "Error: debe iniciar sesion primero";
    if (!SessionManager::isRoot())   return "Error: solo root puede ejecutar MKUSR";
    if (user.empty()) return "Error: -user es obligatorio";
    if (pass.empty()) return "Error: -pass es obligatorio";
    if (grp.empty())  return "Error: -grp es obligatorio";
    if (user.size() > 10) return "Error: -user maximo 10 caracteres";
    if (pass.size() > 10) return "Error: -pass maximo 10 caracteres";
    if (grp.size()  > 10) return "Error: -grp maximo 10 caracteres";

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
        return "Error: el grupo '" + grp + "' no existe";
    }
    if (UsersHelper::findUser(table, user)) {
        file.close();
        return "Error: el usuario '" + user + "' ya existe";
    }
    if (table.count >= MAX_USER_ENTRIES) {
        file.close();
        return "Error: se alcanzo el limite maximo de entradas en users.txt";
    }

    // Agregar nueva entrada de usuario
    UserEntry& e = table.entries[table.count];
    std::memset(&e, 0, sizeof(UserEntry));
    e.id   = UsersHelper::nextId(table);
    e.type = 'U';
    std::strncpy(e.group,    grp.c_str(),  UE_GROUP_LEN - 1);
    std::strncpy(e.name,     user.c_str(), UE_NAME_LEN  - 1);
    std::strncpy(e.password, pass.c_str(), UE_PASS_LEN  - 1);
    table.count++;

    UsersHelper::writeUsersFile(file, sb, partStart,
                                UsersHelper::serializeUsers(table));
    file.close();
    return "MKUSR: usuario '" + user + "' creado con ID " + std::to_string(e.id);
}
