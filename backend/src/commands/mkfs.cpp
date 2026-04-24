#include "../../include/commands/Mkfs.h"
#include "../../include/Structs.h"
#include "../../include/Utilities.h"
#include "../../include/MountedList.h"
#include "../../include/Ext2Helper.h"
#include <cstring>
#include <ctime>
#include <string>

std::string cmdMkfs(const std::string& id, const std::string& type) {

    if (id.empty())     return "Error: -id es obligatorio";
    if (type != "full") return "Error: -type solo acepta 'full'";

    // Buscar particion montada (nueva API: char*)
    const MountedPartition* mp = MountedList::findById(id.c_str());
    if (!mp) return "Error: no hay particion montada con ID " + id;

    auto file = Utilities::OpenFile(mp->path);
    if (!file.is_open())
        return std::string("Error: no se pudo abrir ") + mp->path;

    // Leer MBR para encontrar la particion
    MBR mbr{};
    file.seekg(0);
    file.read(reinterpret_cast<char*>(&mbr), sizeof(MBR));

    Partition* part = nullptr;
    for (int i = 0; i < 4; i++) {
        char idBuf[5] = {0};
        std::strncpy(idBuf, mbr.mbr_partitions[i].part_id, 4);
        if (id == idBuf) {
            part = &mbr.mbr_partitions[i];
            break;
        }
    }
    if (!part) { file.close(); return "Error: particion no encontrada en disco"; }

    int32_t partStart = part->part_start;
    int32_t partSize  = part->part_s;

    // ---- Calcular n (numero de inodos = n, bloques = 3n) ----
    // Formula del enunciado:
    // partSize = sizeof(SB) + n + 3n + n*sizeof(Inode) + 3n*sizeof(FolderBlock)
    // Despejando n:
    // n = floor( (partSize - sizeof(SB)) / (1 + 3 + sizeof(Inode) + 3*sizeof(FolderBlock)) )
    int32_t sbSize    = (int32_t)sizeof(SuperBlock);
    int32_t inodeSize = (int32_t)sizeof(Inode);
    int32_t blockSize = (int32_t)sizeof(FolderBlock); // 64 bytes
    int32_t denom     = 1 + 3 + inodeSize + 3 * blockSize;
    int32_t n         = (partSize - sbSize) / denom;

    if (n <= 2) { file.close(); return "Error: particion demasiado pequena"; }

    // ---- Calcular posiciones de cada zona ----
    int32_t bmInodeStart = partStart + sbSize;
    int32_t bmBlockStart = bmInodeStart + n;
    int32_t inodeStart   = bmBlockStart + n * 3;
    int32_t blockStart   = inodeStart   + n * inodeSize;

    // ---- Construir SuperBlock ----
    SuperBlock sb{};
    sb.s_filesystem_type   = 2;
    sb.s_inodes_count      = n;
    sb.s_blocks_count      = n * 3;
    sb.s_free_inodes_count = n - 2;   // inodo 0 (raiz) e inodo 1 (users.txt) ocupados
    sb.s_free_blocks_count = n * 3 - 2; // bloque 0 (raiz) y bloque 1 (users.txt) ocupados
    sb.s_mtime             = time(nullptr);
    sb.s_umtime            = 0;
    sb.s_mnt_count         = 1;
    sb.s_magic             = 0xEF53;
    sb.s_inode_s           = inodeSize;
    sb.s_block_s           = blockSize;
    sb.s_bm_inode_start    = bmInodeStart;
    sb.s_bm_block_start    = bmBlockStart;
    sb.s_inode_start       = inodeStart;
    sb.s_block_start       = blockStart;
    sb.s_firts_ino         = 2; // primer inodo libre (0=raiz, 1=users.txt)
    sb.s_first_blo         = 2; // primer bloque libre

    // ---- Escribir SuperBlock ----
    file.seekp(partStart);
    file.write(reinterpret_cast<char*>(&sb), sizeof(SuperBlock));

    // ---- Inicializar bitmaps con '0' (libre) ----
    char zero = '0';
    for (int32_t i = 0; i < n; i++) {
        file.seekp(bmInodeStart + i);
        file.write(&zero, 1);
    }
    for (int32_t i = 0; i < n * 3; i++) {
        file.seekp(bmBlockStart + i);
        file.write(&zero, 1);
    }

    // ---- Marcar inodos 0 y 1, bloques 0 y 1 como ocupados ----
    char one = '1';
    file.seekp(bmInodeStart + 0); file.write(&one, 1); // raiz
    file.seekp(bmInodeStart + 1); file.write(&one, 1); // users.txt
    file.seekp(bmBlockStart + 0); file.write(&one, 1); // bloque raiz
    file.seekp(bmBlockStart + 1); file.write(&one, 1); // bloque users.txt

    // ---- Inodo 0: directorio raiz ----
    Inode root{};
    root.i_uid    = 1;
    root.i_gid    = 1;
    root.i_s      = 0;
    root.i_type   = '0'; // carpeta
    std::memcpy(root.i_perm, "664", 3);
    for (int i = 0; i < 15; i++) root.i_block[i] = -1;
    root.i_block[0] = 0; // bloque 0 es el FolderBlock de la raiz
    root.i_ctime = root.i_mtime = root.i_atime = time(nullptr);

    file.seekp(inodeStart);
    file.write(reinterpret_cast<char*>(&root), sizeof(Inode));

    // ---- Bloque 0: FolderBlock de la raiz ----
    FolderBlock rootBlock{};
    std::memcpy(rootBlock.b_content[0].b_name, ".",  2);
    rootBlock.b_content[0].b_inodo = 0;
    std::memcpy(rootBlock.b_content[1].b_name, "..", 3);
    rootBlock.b_content[1].b_inodo = 0;
    rootBlock.b_content[2].b_inodo = -1; // users.txt se agrega despues
    rootBlock.b_content[3].b_inodo = -1;

    file.seekp(blockStart);
    file.write(reinterpret_cast<char*>(&rootBlock), sizeof(FolderBlock));

    // ---- Inodo 1 + Bloque 1: users.txt ----
    // Contenido inicial segun el enunciado
    const char* usersContent = "1,G,root\n1,U,root,root,123\n";
    int32_t usersLen = (int32_t)std::strlen(usersContent);

    Inode usersInode{};
    usersInode.i_uid  = 1;
    usersInode.i_gid  = 1;
    usersInode.i_s    = usersLen;
    usersInode.i_type = '1'; // archivo
    std::memcpy(usersInode.i_perm, "664", 3);
    for (int i = 0; i < 15; i++) usersInode.i_block[i] = -1;
    usersInode.i_block[0] = 1; // bloque 1
    usersInode.i_ctime = usersInode.i_mtime = usersInode.i_atime = time(nullptr);

    file.seekp(inodeStart + sizeof(Inode));
    file.write(reinterpret_cast<char*>(&usersInode), sizeof(Inode));

    // Bloque 1: contenido de users.txt (cabe en 64 bytes)
    FileBlock usersBlock{};
    std::memset(usersBlock.b_content, 0, 64);
    std::memcpy(usersBlock.b_content, usersContent,
                (usersLen < 64) ? usersLen : 64);

    file.seekp(blockStart + sizeof(FileBlock)); // bloque 1 = offset blockStart + 64
    file.write(reinterpret_cast<char*>(&usersBlock), sizeof(FileBlock));

    // ---- Actualizar bloque raiz: agregar entrada de users.txt ----
    rootBlock.b_content[2].b_inodo = 1;
    std::memset(rootBlock.b_content[2].b_name, 0, 12);
    std::memcpy(rootBlock.b_content[2].b_name, "users.txt", 9);

    file.seekp(blockStart);
    file.write(reinterpret_cast<char*>(&rootBlock), sizeof(FolderBlock));

    // ---- Escribir SuperBlock final (con los conteos correctos) ----
    file.seekp(partStart);
    file.write(reinterpret_cast<char*>(&sb), sizeof(SuperBlock));

    file.flush();
    file.close();

    return "MKFS: particion " + id + " formateada como EXT2\n"
           "  Inodos: "  + std::to_string(n) +
           "  Bloques: " + std::to_string(n * 3) +
           "\n  users.txt creado en /";
}
