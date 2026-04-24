#include <cstring>
#include "../../include/commands/Rmusr.h"
#include "../../include/SessionManager.h"
#include "../../include/MountedList.h"
#include "../../include/Utilities.h"
#include "../../include/Ext2Helper.h"
#include "../../include/UsersHelper.h"

std::string cmdRmusr(const std::string& user) {
    if (!SessionManager::isActive()) return "Error: debe iniciar sesion primero";
    if (!SessionManager::isRoot())   return "Error: solo root puede ejecutar RMUSR";
    if (user.empty())                return "Error: -user es obligatorio";
    if (user == "root")              return "Error: no se puede eliminar el usuario root";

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
        if (e.type == 'U' && e.id != 0 &&
            user == e.name) {
            e.id = 0;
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
    return "RMUSR: usuario '" + user + "' eliminado";
}
