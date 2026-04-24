#include "../../include/commands/Mkdir.h"
#include "../../include/SessionManager.h"
#include "../../include/MountedList.h"
#include "../../include/Utilities.h"
#include "../../include/Ext2Helper.h"
#include "../../include/Structs.h"
#include <cstring>
#include <ctime>
#include <string>

// Longitud maxima de cada segmento de path
static const int MAX_PATH_PARTS = 64;
static const int MAX_PART_LEN   = 64;

// Busca el partStart de la particion activa
static int32_t getPartStart(std::fstream& file, const std::string& id) {
    MBR mbr{};
    file.seekg(0);
    file.read(reinterpret_cast<char*>(&mbr), sizeof(MBR));
    for (int i = 0; i < 4; i++) {
        char buf[5] = {0};
        std::strncpy(buf, mbr.mbr_partitions[i].part_id, 4);
        if (id == buf) return mbr.mbr_partitions[i].part_start;
    }
    return -1;
}

// Crea una carpeta en parentIdx con el nombre dado
static bool createFolder(std::fstream& file, SuperBlock& sb,
                         int32_t parentIdx, const char* name,
                         int uid, int gid) {
    int32_t newInodeIdx = Ext2Helper::allocInode(file, sb);
    int32_t newBlockIdx = Ext2Helper::allocBlock(file, sb);
    if (newInodeIdx == -1 || newBlockIdx == -1) return false;

    // Inodo de carpeta nueva
    Inode inode{};
    inode.i_uid  = uid;
    inode.i_gid  = gid;
    inode.i_s    = 0;
    inode.i_type = '0';
    std::memcpy(inode.i_perm, "664", 3);
    for (int i = 0; i < 15; i++) inode.i_block[i] = -1;
    inode.i_block[0] = newBlockIdx;
    inode.i_ctime = inode.i_mtime = inode.i_atime = time(nullptr);
    Ext2Helper::writeInode(file, sb, newInodeIdx, inode);

    // Bloque de la carpeta nueva con . y ..
    FolderBlock fb{};
    std::memcpy(fb.b_content[0].b_name, ".", 1);
    fb.b_content[0].b_inodo = newInodeIdx;
    std::memcpy(fb.b_content[1].b_name, "..", 2);
    fb.b_content[1].b_inodo = parentIdx;
    fb.b_content[2].b_inodo = -1;
    fb.b_content[3].b_inodo = -1;
    Ext2Helper::writeFolderBlock(file, sb, newBlockIdx, fb);

    // Insertar entrada en directorio padre:
    // 1. Buscar una ranura libre en los bloques directos ya existentes
    Inode parentInode = Ext2Helper::readInode(file, sb, parentIdx);
    for (int i = 0; i < 12; i++) {
        if (parentInode.i_block[i] == -1) continue;
        FolderBlock pfb = Ext2Helper::readFolderBlock(file, sb,
                                                       parentInode.i_block[i]);
        for (int j = 0; j < 4; j++) {
            if (pfb.b_content[j].b_inodo == -1) {
                std::memset(pfb.b_content[j].b_name, 0, 12);
                std::strncpy(pfb.b_content[j].b_name, name, 12);
                pfb.b_content[j].b_inodo = newInodeIdx;
                Ext2Helper::writeFolderBlock(file, sb,
                                             parentInode.i_block[i], pfb);
                return true;
            }
        }
    }

    // 2. No habia ranura libre — asignar un nuevo bloque al directorio padre
    for (int i = 0; i < 12; i++) {
        if (parentInode.i_block[i] != -1) continue;
        // Encontramos un apuntador libre en el inodo padre
        int32_t extraBlock = Ext2Helper::allocBlock(file, sb);
        if (extraBlock == -1) return false;

        FolderBlock newPfb{};
        std::memset(newPfb.b_content[0].b_name, 0, 12);
        std::strncpy(newPfb.b_content[0].b_name, name, 12);
        newPfb.b_content[0].b_inodo = newInodeIdx;
        newPfb.b_content[1].b_inodo = -1;
        newPfb.b_content[2].b_inodo = -1;
        newPfb.b_content[3].b_inodo = -1;
        Ext2Helper::writeFolderBlock(file, sb, extraBlock, newPfb);

        parentInode.i_block[i] = extraBlock;
        Ext2Helper::writeInode(file, sb, parentIdx, parentInode);
        return true;
    }

    // No hay apuntadores directos libres en el padre (mas de 48 entradas)
    return false;
}

std::string cmdMkdir(const std::string& path, bool parents) {
    if (!SessionManager::isActive())
        return "Error: debe iniciar sesion primero";
    if (path.empty() || path[0] != '/')
        return "Error: -path debe ser una ruta absoluta";

    // Nueva API MountedList: char*
    const MountedPartition* mp =
        MountedList::findById(SessionManager::current.id.c_str());
    if (!mp) return "Error: particion no encontrada";

    auto file = Utilities::OpenFile(mp->path);
    if (!file.is_open())
        return std::string("Error: no se pudo abrir ") + mp->path;

    int32_t partStart = getPartStart(file, SessionManager::current.id);
    if (partStart == -1) { file.close(); return "Error: particion no encontrada"; }

    SuperBlock sb = Ext2Helper::readSuperBlock(file, partStart);

    // ---- Tokenizar el path sin std::vector ----
    // Usamos un arreglo de strings de tamaño fijo
    char parts[MAX_PATH_PARTS][MAX_PART_LEN];
    int  partCount = 0;

    const char* p   = path.c_str();
    int         pos = 0;

    while (*p) {
        if (*p == '/') {
            if (pos > 0 && partCount < MAX_PATH_PARTS) {
                parts[partCount][pos] = '\0';
                partCount++;
                pos = 0;
            } else {
                pos = 0; // ignorar barras dobles o barra inicial
            }
        } else {
            if (pos < MAX_PART_LEN - 1)
                parts[partCount][pos++] = *p;
        }
        p++;
    }
    // Ultimo segmento
    if (pos > 0 && partCount < MAX_PATH_PARTS) {
        parts[partCount][pos] = '\0';
        partCount++;
    }

    if (partCount == 0) { file.close(); return "Error: path invalido"; }

    int32_t currentIdx = 0; // raiz
    std::string created = "";

    for (int i = 0; i < partCount; i++) {
        const char* part = parts[i];

        // Buscar si ya existe en el directorio actual
        Inode cur = Ext2Helper::readInode(file, sb, currentIdx);
        int32_t foundIdx = -1;

        for (int b = 0; b < 12 && foundIdx == -1; b++) {
            if (cur.i_block[b] == -1) continue;
            FolderBlock fb = Ext2Helper::readFolderBlock(file, sb,
                                                          cur.i_block[b]);
            for (int j = 0; j < 4; j++) {
                if (fb.b_content[j].b_inodo == -1) continue;
                char nameBuf[13] = {0};
                std::strncpy(nameBuf, fb.b_content[j].b_name, 12);
                if (std::string(part) == nameBuf) {
                    foundIdx = fb.b_content[j].b_inodo;
                    break;
                }
            }
        }

        if (foundIdx != -1) {
            // Ya existe — avanzar si es carpeta
            Inode existing = Ext2Helper::readInode(file, sb, foundIdx);
            if (existing.i_type != '0') {
                file.close();
                return std::string("Error: '") + part +
                       "' existe pero no es una carpeta";
            }
            currentIdx = foundIdx;
        } else {
            // No existe
            bool isLast = (i == partCount - 1);
            if (!isLast && !parents) {
                file.close();
                // Construir el path completo hasta el segmento faltante
                std::string missingPath;
                for (int k = 0; k <= i; k++) {
                    missingPath += "/";
                    missingPath += parts[k];
                }
                return "Error: el directorio padre '" + missingPath +
                       "' no existe (use -p para crearlo)";
            }
            // Crear la carpeta
            if (!createFolder(file, sb, currentIdx, part,
                              SessionManager::current.uid,
                              SessionManager::current.gid)) {
                file.close();
                return std::string("Error: no hay espacio para crear '") +
                       part + "'";
            }

            // Volver a buscar el inodo recien creado para avanzar
            Inode cur2 = Ext2Helper::readInode(file, sb, currentIdx);
            for (int b = 0; b < 12; b++) {
                if (cur2.i_block[b] == -1) continue;
                FolderBlock fb2 = Ext2Helper::readFolderBlock(file, sb,
                                                               cur2.i_block[b]);
                for (int j = 0; j < 4; j++) {
                    char nameBuf[13] = {0};
                    std::strncpy(nameBuf, fb2.b_content[j].b_name, 12);
                    if (std::string(part) == nameBuf) {
                        currentIdx = fb2.b_content[j].b_inodo;
                        goto nextPart; // salir de los dos for internos
                    }
                }
            }
            nextPart:;
            created += "/";
            created += part;
        }
    }

    Ext2Helper::writeSuperBlock(file, partStart, sb);
    file.close();

    if (created.empty())
        return "MKDIR: el directorio ya existe -> " + path;
    return "MKDIR: directorio creado -> " + path;
}