#pragma once
#include <cstdint>
#include <ctime>

#pragma pack(push, 1)

// ============================================================
//  ESTRUCTURAS DE DISCO — exactas al enunciado Proyecto 1
//  Carnet: 202308202
// ============================================================

struct Partition {
    char    part_status[1];      // '0'=inactiva, '1'=montada
    char    part_type[1];        // 'P'=primaria, 'E'=extendida, 'L'=lógica
    char    part_fit[1];         // 'B'=best, 'F'=first, 'W'=worst
    int32_t part_start;          // Byte de inicio en el disco (-1 si no existe)
    int32_t part_s;              // Tamaño en bytes
    char    part_name[16];       // Nombre de la partición
    int32_t part_correlative;    // Número correlativo (-1 si no montada)
    char    part_id[4];          // ID asignado al montar ej: "021A"
};

struct MBR {
    int32_t   mbr_tamano;           // Tamaño total del disco en bytes
    time_t    mbr_fecha_creacion;   // Fecha/hora de creación
    int32_t   mbr_dsk_signature;    // Firma aleatoria
    char      dsk_fit[1];           // Fit del disco: 'B','F','W'
    Partition mbr_partitions[4];    // Máximo 4 particiones
};

struct EBR {
    char    part_mount[1];  // '1'=montada, '0'=no montada
    char    part_fit[1];    // 'B','F','W'
    int32_t part_start;     // Byte de inicio de esta lógica
    int32_t part_s;         // Tamaño en bytes
    int32_t part_next;      // Byte del siguiente EBR (-1 si no hay)
    char    part_name[16];  // Nombre de la partición lógica
};

// ============================================================
//  ESTRUCTURAS EXT2 — Fases 2 y 3
// ============================================================

struct SuperBlock {
    int32_t s_filesystem_type;
    int32_t s_inodes_count;
    int32_t s_blocks_count;
    int32_t s_free_blocks_count;
    int32_t s_free_inodes_count;
    time_t  s_mtime;
    time_t  s_umtime;
    int32_t s_mnt_count;
    int32_t s_magic;
    int32_t s_inode_s;
    int32_t s_block_s;
    int32_t s_firts_ino;
    int32_t s_first_blo;
    int32_t s_bm_inode_start;
    int32_t s_bm_block_start;
    int32_t s_inode_start;
    int32_t s_block_start;
};

struct Inode {
    int32_t i_uid;
    int32_t i_gid;
    int32_t i_s;
    time_t  i_atime;
    time_t  i_ctime;
    time_t  i_mtime;
    int32_t i_block[15];
    char    i_type;
    char    i_perm[3];
};

struct Content {
    char    b_name[12];
    int32_t b_inodo;
};

struct FolderBlock  { Content b_content[4]; };
struct FileBlock    { char    b_content[64]; };
struct PointerBlock { int32_t b_pointers[16]; };

#pragma pack(pop)
