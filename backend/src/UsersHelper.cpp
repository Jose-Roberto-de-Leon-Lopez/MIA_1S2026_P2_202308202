#include "../include/UsersHelper.h"
#include "../include/Ext2Helper.h"
#include <sstream>
#include <cstring>

namespace UsersHelper {

// ---- Leer users.txt desde EXT2 --------------------------------
std::string readUsersFile(std::fstream& file, const SuperBlock& sb) {
    // users.txt siempre está en el inodo 1 (creado por MKFS)
    Inode inode = Ext2Helper::readInode(file, sb, 1);
    return Ext2Helper::readFileContent(file, sb, inode);
}

// ---- Escribir users.txt en EXT2 --------------------------------
bool writeUsersFile(std::fstream& file, SuperBlock& sb,
                    int32_t partStart, const std::string& content) {
    Inode inode = Ext2Helper::readInode(file, sb, 1);

    // Liberar todos los bloques directos anteriores en el bitmap
    for (int i = 0; i < 12; i++) {
        if (inode.i_block[i] == -1) break;
        char zero = '0';
        file.seekp(sb.s_bm_block_start + inode.i_block[i]);
        file.write(&zero, 1);
        sb.s_free_blocks_count++;
        inode.i_block[i] = -1;
    }
    inode.i_s = 0;

    // Escribir nuevo contenido (puede ocupar varios bloques)
    bool ok = Ext2Helper::writeFileContent(file, sb, inode, content);
    if (!ok) return false;

    Ext2Helper::writeInode(file, sb, 1, inode);
    Ext2Helper::writeSuperBlock(file, partStart, sb);
    return true;
}

// ---- parseUsers -----------------------------------------------
// Parsea el contenido de users.txt y rellena la UserTable.
// Formato de cada línea:
//   id,G,nombre_grupo
//   id,U,nombre_grupo,nombre_usuario,contraseña
void parseUsers(const std::string& content, UserTable& table) {
    table.count = 0;

    std::istringstream ss(content);
    std::string line;

    while (std::getline(ss, line) && table.count < MAX_USER_ENTRIES) {
        if (line.empty()) continue;

        // Dividir por comas manualmente (sin std::vector)
        char cols[6][64];
        int  colCount = 0;
        std::memset(cols, 0, sizeof(cols));

        const char* p   = line.c_str();
        int         col = 0;
        int         pos = 0;

        while (*p && col < 6) {
            if (*p == ',') {
                cols[col][pos] = '\0';
                col++;
                pos = 0;
            } else {
                if (pos < 63) cols[col][pos++] = *p;
            }
            p++;
        }
        cols[col][pos] = '\0'; // última columna
        colCount = col + 1;

        if (colCount < 3) continue;

        UserEntry& e = table.entries[table.count];
        std::memset(&e, 0, sizeof(UserEntry));

        // ID
        e.id = std::atoi(cols[0]);

        // Tipo
        e.type = cols[1][0];

        if (e.type == 'G' && colCount >= 3) {
            std::strncpy(e.name, cols[2], UE_NAME_LEN - 1);
        } else if (e.type == 'U' && colCount >= 5) {
            std::strncpy(e.group,    cols[2], UE_GROUP_LEN - 1);
            std::strncpy(e.name,     cols[3], UE_NAME_LEN  - 1);
            std::strncpy(e.password, cols[4], UE_PASS_LEN  - 1);
        } else {
            continue; // línea malformada, ignorar
        }

        table.count++;
    }
}

// ---- serializeUsers -------------------------------------------
std::string serializeUsers(const UserTable& table) {
    std::string out;
    for (int i = 0; i < table.count; i++) {
        const UserEntry& e = table.entries[i];
        out += std::to_string(e.id);
        out += ',';
        out += e.type;
        out += ',';
        if (e.type == 'G') {
            out += e.name;
        } else {
            out += e.group;
            out += ',';
            out += e.name;
            out += ',';
            out += e.password;
        }
        out += '\n';
    }
    return out;
}

// ---- findUser -------------------------------------------------
const UserEntry* findUser(const UserTable& table, const std::string& name) {
    for (int i = 0; i < table.count; i++) {
        const UserEntry& e = table.entries[i];
        if (e.type == 'U' && e.id != 0 &&
            name == e.name)
            return &e;
    }
    return nullptr;
}

// ---- findGroup ------------------------------------------------
const UserEntry* findGroup(const UserTable& table, const std::string& name) {
    for (int i = 0; i < table.count; i++) {
        const UserEntry& e = table.entries[i];
        if (e.type == 'G' && e.id != 0 &&
            name == e.name)
            return &e;
    }
    return nullptr;
}

// ---- nextId ---------------------------------------------------
int nextId(const UserTable& table) {
    int maxId = 0;
    for (int i = 0; i < table.count; i++)
        if (table.entries[i].id > maxId)
            maxId = table.entries[i].id;
    return maxId + 1;
}

} // namespace UsersHelper