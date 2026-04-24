#pragma once
#include <cstring>

// ============================================================
//  Lista en RAM de particiones montadas — SIN estructuras STL
//  Capacidad máxima: 104 entradas (26 discos × 4 particiones)
//
//  Generación de ID:
//    Últimos 2 dígitos del carnet (02) + número de partición
//    dentro del disco + letra del disco (A, B, C…)
//
//  Mismo disco   → incrementa el número, misma letra
//  Disco distinto → siguiente letra, reinicia número en 1
// ============================================================

// Longitud máxima de cada campo (incluye el '\0' final)
static const int MP_PATH_LEN = 256;
static const int MP_NAME_LEN = 64;
static const int MP_ID_LEN   = 8;

// Número máximo de particiones montadas simultáneamente
static const int MAX_MOUNTED = 104;

struct MountedPartition {
    char id  [MP_ID_LEN];    // ej: "021A"
    char path[MP_PATH_LEN];  // ruta al .mia
    char name[MP_NAME_LEN];  // nombre de la partición
    bool used;               // true si la entrada está activa
};

namespace MountedList {

    // Arreglo global en RAM — definido en MountedList.cpp
    extern MountedPartition partitions[MAX_MOUNTED];
    extern int              count;        // número de entradas activas

    // Genera el ID para una nueva partición según su disco
    // Devuelve el ID como string terminado en '\0' (máx 7 chars + '\0')
    void generateId(const char* diskPath, char outId[MP_ID_LEN]);

    // Busca una partición montada por su ID
    // Devuelve puntero a la entrada o nullptr si no existe
    const MountedPartition* findById(const char* id);

    // Agrega una nueva partición montada
    // Devuelve false si ya no hay espacio
    bool add(const char* id, const char* path, const char* name);

} // namespace MountedList