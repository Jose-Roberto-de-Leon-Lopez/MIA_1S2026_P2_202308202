#include "../../include/commands/Mkfile.h"
#include "../../include/commands/Mkdir.h"
#include "../../include/SessionManager.h"
#include "../../include/MountedList.h"
#include "../../include/Utilities.h"
#include "../../include/Ext2Helper.h"
#include "../../include/Structs.h"
#include <cstring>
#include <ctime>
#include <fstream>
#include <sstream>
#include <string>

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

std::string cmdMkfile(const std::string& path, bool parents,
                      int size, const std::string& cont) {
    if (!SessionManager::isActive())
        return "Error: debe iniciar sesion primero";
    if (path.empty() || path[0] != '/')
        return "Error: -path debe ser una ruta absoluta";

    // ---- Validar size ----
    if (size < 0)
        return "Error: -size no puede ser negativo";

    // ---- Determinar contenido del archivo ----
    std::string content;

    if (!cont.empty()) {
        // Leer desde archivo real del sistema Linux
        std::ifstream realFile(cont);
        if (!realFile.is_open())
            return "Error: no se pudo abrir el archivo de contenido: " + cont;
        std::ostringstream buf;
        buf << realFile.rdbuf();
        content = buf.str();
    } else if (size > 0) {
        // Generar contenido con 0123456789 repetido
        content.reserve(size);
        for (int i = 0; i < size; i++)
            content += (char)('0' + (i % 10));
    }
    // size == 0 y cont vacio → archivo vacio

    // ---- Crear carpetas padres si se pide con -r ----
    if (parents) {
        size_t lastSlash = path.rfind('/');
        if (lastSlash > 0) {
            std::string parentPath = path.substr(0, lastSlash);
            std::string mkdirResult = cmdMkdir(parentPath, true);
            // Solo abortar si el error no es "ya existe"
            if (mkdirResult.find("Error") != std::string::npos &&
                mkdirResult.find("ya existe") == std::string::npos)
                return mkdirResult;
        }
    }

    // ---- Abrir disco de la sesion activa (nueva API: char*) ----
    const MountedPartition* mp =
        MountedList::findById(SessionManager::current.id.c_str());
    if (!mp) return "Error: particion no encontrada";

    auto file = Utilities::OpenFile(mp->path);
    if (!file.is_open())
        return std::string("Error: no se pudo abrir ") + mp->path;

    int32_t partStart = getPartStart(file, SessionManager::current.id);
    if (partStart == -1) { file.close(); return "Error: particion no encontrada"; }

    SuperBlock sb = Ext2Helper::readSuperBlock(file, partStart);

    // ---- Separar nombre del archivo y directorio padre ----
    size_t lastSlash = path.rfind('/');
    std::string parentPath = (lastSlash == 0) ? "/" : path.substr(0, lastSlash);
    std::string fileName   = path.substr(lastSlash + 1);

    if (fileName.empty())       { file.close(); return "Error: path invalido"; }
    if (fileName.size() > 12)   { file.close(); return "Error: nombre de archivo demasiado largo (max 12)"; }

    // ---- Resolver directorio padre ----
    int32_t parentIdx = Ext2Helper::resolvePath(file, sb, parentPath);
    if (parentIdx == -1) {
        file.close();
        return "Error: el directorio padre no existe (use -r para crearlo)";
    }

    // ---- Verificar que no exista ya el archivo ----
    Inode parentInode = Ext2Helper::readInode(file, sb, parentIdx);
    for (int b = 0; b < 12; b++) {
        if (parentInode.i_block[b] == -1) continue;
        FolderBlock fb = Ext2Helper::readFolderBlock(file, sb,
                                                      parentInode.i_block[b]);
        for (int j = 0; j < 4; j++) {
            if (fb.b_content[j].b_inodo == -1) continue;
            char nameBuf[13] = {0};
            std::strncpy(nameBuf, fb.b_content[j].b_name, 12);
            if (fileName == nameBuf) {
                file.close();
                return "Error: el archivo '" + fileName + "' ya existe";
            }
        }
    }

    // ---- Crear inodo del archivo ----
    int32_t newInodeIdx = Ext2Helper::allocInode(file, sb);
    if (newInodeIdx == -1) { file.close(); return "Error: no hay inodos libres"; }

    Inode newInode{};
    newInode.i_uid  = SessionManager::current.uid;
    newInode.i_gid  = SessionManager::current.gid;
    newInode.i_s    = (int32_t)content.size();
    newInode.i_type = '1'; // archivo
    std::memcpy(newInode.i_perm, "664", 3);
    for (int i = 0; i < 15; i++) newInode.i_block[i] = -1;
    newInode.i_ctime = newInode.i_mtime = newInode.i_atime = time(nullptr);

    // ---- Escribir contenido en bloques (soporta indirectos via Ext2Helper) ----
    if (!content.empty()) {
        if (!Ext2Helper::writeFileContent(file, sb, newInode, content)) {
            file.close();
            return "Error: no hay bloques libres suficientes";
        }
    }

    Ext2Helper::writeInode(file, sb, newInodeIdx, newInode);

    // ---- Insertar entrada en el directorio padre ----
    // Re-leer parentInode porque sb puede haber cambiado
    parentInode = Ext2Helper::readInode(file, sb, parentIdx);

    // 1. Buscar ranura libre en bloques ya existentes del padre
    for (int b = 0; b < 12; b++) {
        if (parentInode.i_block[b] == -1) continue;
        FolderBlock fb = Ext2Helper::readFolderBlock(file, sb,
                                                      parentInode.i_block[b]);
        for (int j = 0; j < 4; j++) {
            if (fb.b_content[j].b_inodo == -1) {
                std::memset(fb.b_content[j].b_name, 0, 12);
                std::strncpy(fb.b_content[j].b_name, fileName.c_str(), 12);
                fb.b_content[j].b_inodo = newInodeIdx;
                Ext2Helper::writeFolderBlock(file, sb,
                                             parentInode.i_block[b], fb);
                Ext2Helper::writeSuperBlock(file, partStart, sb);
                file.close();
                return "MKFILE: archivo creado -> " + path +
                       " (" + std::to_string(content.size()) + " bytes)";
            }
        }
    }

    // 2. No habia ranura — asignar nuevo bloque al directorio padre
    for (int b = 0; b < 12; b++) {
        if (parentInode.i_block[b] != -1) continue;
        int32_t extraBlock = Ext2Helper::allocBlock(file, sb);
        if (extraBlock == -1) break;

        FolderBlock newFb{};
        std::memset(newFb.b_content[0].b_name, 0, 12);
        std::strncpy(newFb.b_content[0].b_name, fileName.c_str(), 12);
        newFb.b_content[0].b_inodo = newInodeIdx;
        newFb.b_content[1].b_inodo = -1;
        newFb.b_content[2].b_inodo = -1;
        newFb.b_content[3].b_inodo = -1;
        Ext2Helper::writeFolderBlock(file, sb, extraBlock, newFb);

        parentInode.i_block[b] = extraBlock;
        Ext2Helper::writeInode(file, sb, parentIdx, parentInode);
        Ext2Helper::writeSuperBlock(file, partStart, sb);
        file.close();
        return "MKFILE: archivo creado -> " + path +
               " (" + std::to_string(content.size()) + " bytes)";
    }

    file.close();
    return "Error: no hay espacio en el directorio padre";
}