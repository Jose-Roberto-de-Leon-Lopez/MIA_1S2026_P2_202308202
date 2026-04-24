#include <cstring>
#include "../../include/commands/Login.h"
#include "../../include/MountedList.h"
#include "../../include/Utilities.h"
#include "../../include/Ext2Helper.h"
#include "../../include/UsersHelper.h"
#include "../../include/SessionManager.h"

std::string cmdLogin(const std::string& user, const std::string& pass,
                     const std::string& id) {
    if (user.empty()) return "Error: -user es obligatorio";
    if (pass.empty()) return "Error: -pass es obligatorio";
    if (id.empty())   return "Error: -id es obligatorio";

    if (SessionManager::isActive())
        return "Error: ya hay una sesion activa ("
               + SessionManager::current.user + ")";

    const MountedPartition* mp = MountedList::findById(id.c_str());
    if (!mp) return "Error: no hay particion montada con ID " + id;

    auto file = Utilities::OpenFile(mp->path);
    if (!file.is_open()) return std::string("Error: no se pudo abrir ") + mp->path;

    // Leer MBR para encontrar el start de la partición
    MBR mbr{};
    file.seekg(0);
    file.read(reinterpret_cast<char*>(&mbr), sizeof(MBR));

    int32_t partStart = -1;
    for (int i = 0; i < 4; i++) {
        char idBuf[5] = {0};
        std::strncpy(idBuf, mbr.mbr_partitions[i].part_id, 4);
        if (id == idBuf) {
            partStart = mbr.mbr_partitions[i].part_start;
            break;
        }
    }
    if (partStart == -1) { file.close(); return "Error: particion no encontrada"; }

    SuperBlock sb = Ext2Helper::readSuperBlock(file, partStart);
    if (sb.s_magic != 0xEF53) {
        file.close();
        return "Error: la particion " + id + " no esta formateada (ejecute MKFS)";
    }

    // Leer y parsear users.txt sin STL
    std::string content = UsersHelper::readUsersFile(file, sb);
    file.close();

    UserTable table;
    UsersHelper::parseUsers(content, table);

    const UserEntry* u = UsersHelper::findUser(table, user);
    if (!u)             return "Error: usuario '" + user + "' no existe";
    if (pass != u->password) return "Error: contrasena incorrecta";

    // Obtener GID del grupo del usuario
    int gid = 0;
    const UserEntry* g = UsersHelper::findGroup(table, u->group);
    if (g) gid = g->id;

    SessionManager::login(user, u->id, gid, id);
    return "LOGIN: bienvenido " + user;
}
