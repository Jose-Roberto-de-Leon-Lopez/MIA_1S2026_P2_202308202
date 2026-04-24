#pragma once
#include <string>
#include <fstream>
#include "Structs.h"

// ============================================================
//  Ext2Helper — operaciones sobre el sistema EXT2 en disco
//  Todos los comandos que tocan archivos usan estas funciones.
//  NO se usa el sistema de archivos de Linux para nada.
// ============================================================
namespace Ext2Helper {

    // Lee el SuperBlock de una partición
    SuperBlock readSuperBlock(std::fstream& file, int32_t partStart);

    // Escribe el SuperBlock actualizado
    void writeSuperBlock(std::fstream& file, int32_t partStart,
                         const SuperBlock& sb);

    // Lee un Inodo por su índice
    Inode readInode(std::fstream& file, const SuperBlock& sb, int32_t idx);

    // Escribe un Inodo por su índice
    void writeInode(std::fstream& file, const SuperBlock& sb,
                    int32_t idx, const Inode& inode);

    // Lee un FolderBlock por su índice de bloque
    FolderBlock readFolderBlock(std::fstream& file, const SuperBlock& sb,
                                int32_t blockIdx);

    // Escribe un FolderBlock
    void writeFolderBlock(std::fstream& file, const SuperBlock& sb,
                          int32_t blockIdx, const FolderBlock& fb);

    // Lee un FileBlock por su índice de bloque
    FileBlock readFileBlock(std::fstream& file, const SuperBlock& sb,
                            int32_t blockIdx);

    // Escribe un FileBlock
    void writeFileBlock(std::fstream& file, const SuperBlock& sb,
                        int32_t blockIdx, const FileBlock& fb);

    // Reserva el siguiente inodo libre — devuelve su índice o -1
    int32_t allocInode(std::fstream& file, SuperBlock& sb);

    // Reserva el siguiente bloque libre — devuelve su índice o -1
    int32_t allocBlock(std::fstream& file, SuperBlock& sb);

    // Lee el contenido completo de un archivo dado su inodo
    std::string readFileContent(std::fstream& file, const SuperBlock& sb,
                                const Inode& inode);

    // Escribe contenido en un archivo dado su inodo (ya reservado)
    // Devuelve true si tuvo éxito
    bool writeFileContent(std::fstream& file, SuperBlock& sb,
                          Inode& inode, const std::string& content);

    // Navega una ruta absoluta desde la raíz
    // Devuelve el índice del inodo final, o -1 si no existe
    int32_t resolvePath(std::fstream& file, const SuperBlock& sb,
                        const std::string& path);

    // Crea un archivo en la ruta dada con el contenido indicado
    // Devuelve el índice del inodo creado, o -1 si falló
    int32_t createFile(std::fstream& file, SuperBlock& sb,
                       const std::string& path, const std::string& content,
                       int uid, int gid, const std::string& perm);
}
