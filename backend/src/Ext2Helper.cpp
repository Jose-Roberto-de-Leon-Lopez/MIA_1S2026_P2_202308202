#include "../include/Ext2Helper.h"
#include <cstring>
#include <sstream>

namespace Ext2Helper {

// ---- SuperBlock ------------------------------------------------
SuperBlock readSuperBlock(std::fstream& file, int32_t partStart) {
    SuperBlock sb{};
    file.seekg(partStart);
    file.read(reinterpret_cast<char*>(&sb), sizeof(SuperBlock));
    return sb;
}

void writeSuperBlock(std::fstream& file, int32_t partStart,
                     const SuperBlock& sb) {
    file.seekp(partStart);
    file.write(reinterpret_cast<const char*>(&sb), sizeof(SuperBlock));
    file.flush();
}

// ---- Inodos ----------------------------------------------------
Inode readInode(std::fstream& file, const SuperBlock& sb, int32_t idx) {
    Inode inode{};
    file.seekg(sb.s_inode_start + idx * sizeof(Inode));
    file.read(reinterpret_cast<char*>(&inode), sizeof(Inode));
    return inode;
}

void writeInode(std::fstream& file, const SuperBlock& sb,
                int32_t idx, const Inode& inode) {
    file.seekp(sb.s_inode_start + idx * sizeof(Inode));
    file.write(reinterpret_cast<const char*>(&inode), sizeof(Inode));
    file.flush();
}

// ---- Bloques ---------------------------------------------------
FolderBlock readFolderBlock(std::fstream& file, const SuperBlock& sb,
                             int32_t blockIdx) {
    FolderBlock fb{};
    file.seekg(sb.s_block_start + blockIdx * sizeof(FolderBlock));
    file.read(reinterpret_cast<char*>(&fb), sizeof(FolderBlock));
    return fb;
}

void writeFolderBlock(std::fstream& file, const SuperBlock& sb,
                      int32_t blockIdx, const FolderBlock& fb) {
    file.seekp(sb.s_block_start + blockIdx * sizeof(FolderBlock));
    file.write(reinterpret_cast<const char*>(&fb), sizeof(FolderBlock));
    file.flush();
}

FileBlock readFileBlock(std::fstream& file, const SuperBlock& sb,
                         int32_t blockIdx) {
    FileBlock fb{};
    file.seekg(sb.s_block_start + blockIdx * sizeof(FileBlock));
    file.read(reinterpret_cast<char*>(&fb), sizeof(FileBlock));
    return fb;
}

void writeFileBlock(std::fstream& file, const SuperBlock& sb,
                    int32_t blockIdx, const FileBlock& fb) {
    file.seekp(sb.s_block_start + blockIdx * sizeof(FileBlock));
    file.write(reinterpret_cast<const char*>(&fb), sizeof(FileBlock));
    file.flush();
}

// ---- Bitmaps ---------------------------------------------------
int32_t allocInode(std::fstream& file, SuperBlock& sb) {
    for (int32_t i = 0; i < sb.s_inodes_count; i++) {
        char bit;
        file.seekg(sb.s_bm_inode_start + i);
        file.read(&bit, 1);
        if (bit == '0') {
            char one = '1';
            file.seekp(sb.s_bm_inode_start + i);
            file.write(&one, 1);
            sb.s_free_inodes_count--;
            return i;
        }
    }
    return -1;
}

int32_t allocBlock(std::fstream& file, SuperBlock& sb) {
    for (int32_t i = 0; i < sb.s_blocks_count; i++) {
        char bit;
        file.seekg(sb.s_bm_block_start + i);
        file.read(&bit, 1);
        if (bit == '0') {
            char one = '1';
            file.seekp(sb.s_bm_block_start + i);
            file.write(&one, 1);
            sb.s_free_blocks_count--;
            return i;
        }
    }
    return -1;
}

// ---- Helpers internos para bloques indirectos ------------------

// Lee un PointerBlock por su indice de bloque
// Todos los bloques (FolderBlock, FileBlock, PointerBlock) ocupan 64 bytes,
// por eso se usa sizeof(FolderBlock) como unidad de desplazamiento.
static PointerBlock readPointerBlock(std::fstream& file, const SuperBlock& sb,
                                      int32_t blockIdx) {
    PointerBlock pb{};
    file.seekg(sb.s_block_start + blockIdx * (int32_t)sizeof(FolderBlock));
    file.read(reinterpret_cast<char*>(&pb), sizeof(PointerBlock));
    return pb;
}

// Escribe un PointerBlock por su indice de bloque
static void writePointerBlock(std::fstream& file, const SuperBlock& sb,
                               int32_t blockIdx, const PointerBlock& pb) {
    file.seekp(sb.s_block_start + blockIdx * (int32_t)sizeof(FolderBlock));
    file.write(reinterpret_cast<const char*>(&pb), sizeof(PointerBlock));
    file.flush();
}

// Agrega el contenido de un FileBlock al string, respetando el tamaño real
static void appendBlock(std::fstream& file, const SuperBlock& sb,
                         int32_t blockIdx, std::string& content, int totalSize) {
    int remaining = totalSize - (int)content.size();
    if (remaining <= 0) return;
    FileBlock fb = readFileBlock(file, sb, blockIdx);
    int toRead = std::min(remaining, 64);
    content.append(fb.b_content, toRead);
}

// ---- Lectura de contenido de archivos -------------------------
// Soporta bloques directos (0-11), indirecto simple (12),
// indirecto doble (13) e indirecto triple (14).
std::string readFileContent(std::fstream& file, const SuperBlock& sb,
                             const Inode& inode) {
    std::string content;

    // Bloques directos 0-11
    for (int i = 0; i < 12; i++) {
        if (inode.i_block[i] == -1) break;
        appendBlock(file, sb, inode.i_block[i], content, inode.i_s);
        if ((int)content.size() >= inode.i_s) return content;
    }

    // Indirecto simple (bloque 12)
    // inode -> PointerBlock -> [bloque0, bloque1, ..., bloque15]
    if (inode.i_block[12] != -1) {
        PointerBlock pb = readPointerBlock(file, sb, inode.i_block[12]);
        for (int i = 0; i < 16; i++) {
            if (pb.b_pointers[i] == -1) break;
            appendBlock(file, sb, pb.b_pointers[i], content, inode.i_s);
            if ((int)content.size() >= inode.i_s) return content;
        }
    }

    // Indirecto doble (bloque 13)
    // inode -> PB1 -> [PB2_0, PB2_1, ...] -> [datos]
    if (inode.i_block[13] != -1) {
        PointerBlock pb1 = readPointerBlock(file, sb, inode.i_block[13]);
        for (int i = 0; i < 16; i++) {
            if (pb1.b_pointers[i] == -1) break;
            PointerBlock pb2 = readPointerBlock(file, sb, pb1.b_pointers[i]);
            for (int j = 0; j < 16; j++) {
                if (pb2.b_pointers[j] == -1) break;
                appendBlock(file, sb, pb2.b_pointers[j], content, inode.i_s);
                if ((int)content.size() >= inode.i_s) return content;
            }
        }
    }

    // Indirecto triple (bloque 14)
    // inode -> PB1 -> [PB2] -> [PB3] -> [datos]
    if (inode.i_block[14] != -1) {
        PointerBlock pb1 = readPointerBlock(file, sb, inode.i_block[14]);
        for (int i = 0; i < 16; i++) {
            if (pb1.b_pointers[i] == -1) break;
            PointerBlock pb2 = readPointerBlock(file, sb, pb1.b_pointers[i]);
            for (int j = 0; j < 16; j++) {
                if (pb2.b_pointers[j] == -1) break;
                PointerBlock pb3 = readPointerBlock(file, sb, pb2.b_pointers[j]);
                for (int k = 0; k < 16; k++) {
                    if (pb3.b_pointers[k] == -1) break;
                    appendBlock(file, sb, pb3.b_pointers[k], content, inode.i_s);
                    if ((int)content.size() >= inode.i_s) return content;
                }
            }
        }
    }

    return content;
}

// ---- Escritura de contenido de archivos -----------------------
// Soporta bloques directos (0-11), indirecto simple (12),
// indirecto doble (13) e indirecto triple (14).
bool writeFileContent(std::fstream& file, SuperBlock& sb,
                      Inode& inode, const std::string& content) {
    size_t written = 0;
    size_t total   = content.size();

    // Escribe un chunk de 64 bytes (o menos) en el bloque indicado
    auto writeChunk = [&](int32_t blockIdx) {
        FileBlock fb{};
        std::memset(fb.b_content, 0, 64);
        size_t chunk = std::min((size_t)64, total - written);
        std::memcpy(fb.b_content, content.c_str() + written, chunk);
        writeFileBlock(file, sb, blockIdx, fb);
        written += chunk;
    };

    // Bloques directos 0-11
    for (int i = 0; i < 12 && written < total; i++) {
        int32_t nb = allocBlock(file, sb);
        if (nb == -1) return false;
        inode.i_block[i] = nb;
        writeChunk(nb);
    }

    // Indirecto simple (bloque 12)
    if (written < total) {
        int32_t pbIdx = allocBlock(file, sb);
        if (pbIdx == -1) return false;
        inode.i_block[12] = pbIdx;
        PointerBlock pb{};
        for (int i = 0; i < 16; i++) pb.b_pointers[i] = -1;

        for (int i = 0; i < 16 && written < total; i++) {
            int32_t nb = allocBlock(file, sb);
            if (nb == -1) return false;
            pb.b_pointers[i] = nb;
            writeChunk(nb);
        }
        writePointerBlock(file, sb, pbIdx, pb);
    }

    // Indirecto doble (bloque 13)
    if (written < total) {
        int32_t pb1Idx = allocBlock(file, sb);
        if (pb1Idx == -1) return false;
        inode.i_block[13] = pb1Idx;
        PointerBlock pb1{};
        for (int i = 0; i < 16; i++) pb1.b_pointers[i] = -1;

        for (int i = 0; i < 16 && written < total; i++) {
            int32_t pb2Idx = allocBlock(file, sb);
            if (pb2Idx == -1) return false;
            pb1.b_pointers[i] = pb2Idx;
            PointerBlock pb2{};
            for (int j = 0; j < 16; j++) pb2.b_pointers[j] = -1;

            for (int j = 0; j < 16 && written < total; j++) {
                int32_t nb = allocBlock(file, sb);
                if (nb == -1) return false;
                pb2.b_pointers[j] = nb;
                writeChunk(nb);
            }
            writePointerBlock(file, sb, pb2Idx, pb2);
        }
        writePointerBlock(file, sb, pb1Idx, pb1);
    }

    // Indirecto triple (bloque 14)
    if (written < total) {
        int32_t pb1Idx = allocBlock(file, sb);
        if (pb1Idx == -1) return false;
        inode.i_block[14] = pb1Idx;
        PointerBlock pb1{};
        for (int i = 0; i < 16; i++) pb1.b_pointers[i] = -1;

        for (int i = 0; i < 16 && written < total; i++) {
            int32_t pb2Idx = allocBlock(file, sb);
            if (pb2Idx == -1) return false;
            pb1.b_pointers[i] = pb2Idx;
            PointerBlock pb2{};
            for (int j = 0; j < 16; j++) pb2.b_pointers[j] = -1;

            for (int j = 0; j < 16 && written < total; j++) {
                int32_t pb3Idx = allocBlock(file, sb);
                if (pb3Idx == -1) return false;
                pb2.b_pointers[j] = pb3Idx;
                PointerBlock pb3{};
                for (int k = 0; k < 16; k++) pb3.b_pointers[k] = -1;

                for (int k = 0; k < 16 && written < total; k++) {
                    int32_t nb = allocBlock(file, sb);
                    if (nb == -1) return false;
                    pb3.b_pointers[k] = nb;
                    writeChunk(nb);
                }
                writePointerBlock(file, sb, pb3Idx, pb3);
            }
            writePointerBlock(file, sb, pb2Idx, pb2);
        }
        writePointerBlock(file, sb, pb1Idx, pb1);
    }

    inode.i_s = (int32_t)total;
    return (written == total);
}

// ---- Navegacion de rutas --------------------------------------
int32_t resolvePath(std::fstream& file, const SuperBlock& sb,
                    const std::string& path) {
    if (path == "/") return 0;

    std::istringstream ss(path);
    std::string token;
    int32_t currentInode = 0;

    while (std::getline(ss, token, '/')) {
        if (token.empty()) continue;

        Inode cur = readInode(file, sb, currentInode);
        bool found = false;

        for (int i = 0; i < 12 && !found; i++) {
            if (cur.i_block[i] == -1) continue;
            FolderBlock fb = readFolderBlock(file, sb, cur.i_block[i]);

            for (int j = 0; j < 4; j++) {
                if (fb.b_content[j].b_inodo == -1) continue;
                char nameBuf[13] = {0};
                std::strncpy(nameBuf, fb.b_content[j].b_name, 12);
                if (token == nameBuf) {
                    currentInode = fb.b_content[j].b_inodo;
                    found = true;
                    break;
                }
            }
        }
        if (!found) return -1;
    }
    return currentInode;
}

// ---- Crear archivo --------------------------------------------
int32_t createFile(std::fstream& file, SuperBlock& sb,
                   const std::string& path, const std::string& content,
                   int uid, int gid, const std::string& perm) {
    size_t lastSlash = path.rfind('/');
    std::string parentPath = (lastSlash == 0) ? "/" : path.substr(0, lastSlash);
    std::string fileName   = path.substr(lastSlash + 1);

    if (fileName.size() > 12) return -1;

    int32_t parentIdx = resolvePath(file, sb, parentPath);
    if (parentIdx == -1) return -1;

    int32_t newInodeIdx = allocInode(file, sb);
    if (newInodeIdx == -1) return -1;

    Inode newInode{};
    newInode.i_uid  = uid;
    newInode.i_gid  = gid;
    newInode.i_type = '1';
    std::memset(newInode.i_perm, 0, 3);
    std::strncpy(newInode.i_perm, perm.c_str(), 3);
    for (int i = 0; i < 15; i++) newInode.i_block[i] = -1;
    newInode.i_ctime = newInode.i_mtime = newInode.i_atime = time(nullptr);

    if (!writeFileContent(file, sb, newInode, content)) return -1;

    writeInode(file, sb, newInodeIdx, newInode);

    Inode parentInode = readInode(file, sb, parentIdx);
    for (int i = 0; i < 12; i++) {
        if (parentInode.i_block[i] == -1) continue;
        FolderBlock fb = readFolderBlock(file, sb, parentInode.i_block[i]);
        for (int j = 0; j < 4; j++) {
            if (fb.b_content[j].b_inodo == -1) {
                std::memset(fb.b_content[j].b_name, 0, 12);
                std::strncpy(fb.b_content[j].b_name, fileName.c_str(), 12);
                fb.b_content[j].b_inodo = newInodeIdx;
                writeFolderBlock(file, sb, parentInode.i_block[i], fb);
                return newInodeIdx;
            }
        }
    }
    return -1;
}

} // namespace Ext2Helper