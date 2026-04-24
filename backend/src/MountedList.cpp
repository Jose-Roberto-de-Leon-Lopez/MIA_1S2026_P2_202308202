#include "../include/MountedList.h"
#include <cstring>
#include <cstdio>

namespace MountedList {

// ---- Datos globales en RAM (sin STL) --------------------------
MountedPartition partitions[MAX_MOUNTED];
int              count = 0;

// ---- Inicialización automática --------------------------------
// Marca todas las entradas como libres al arrancar el programa.
// Se llama desde generateId/add la primera vez de forma implícita,
// pero como los globals se inicializan a cero en C++, 'used = false'
// está garantizado sin necesidad de un constructor explícito.

// ---- generateId -----------------------------------------------
void generateId(const char* diskPath, char outId[MP_ID_LEN]) {
    // Carnet 202308202 → últimos 2 dígitos = "02"
    const char* carnet = "02";

    // 1. Encontrar qué letra corresponde a este disco.
    //    Cada disco distinto recibe la siguiente letra del abecedario
    //    según el orden en que fue montado por primera vez.
    //    Recorremos las entradas activas para construir el mapeo
    //    sin usar ninguna estructura STL.

    // Tabla de discos ya conocidos (máx 26, una por letra)
    char knownPaths[26][MP_PATH_LEN];
    int  knownCount = 0;

    for (int i = 0; i < MAX_MOUNTED; i++) {
        if (!partitions[i].used) continue;

        // ¿Ya está este path en knownPaths?
        bool found = false;
        for (int k = 0; k < knownCount; k++) {
            if (std::strncmp(knownPaths[k], partitions[i].path,
                             MP_PATH_LEN) == 0) {
                found = true;
                break;
            }
        }
        if (!found && knownCount < 26) {
            std::strncpy(knownPaths[knownCount], partitions[i].path,
                         MP_PATH_LEN - 1);
            knownPaths[knownCount][MP_PATH_LEN - 1] = '\0';
            knownCount++;
        }
    }

    // 2. Buscar si diskPath ya está registrado
    int diskIndex = -1;
    for (int k = 0; k < knownCount; k++) {
        if (std::strncmp(knownPaths[k], diskPath, MP_PATH_LEN) == 0) {
            diskIndex = k;
            break;
        }
    }
    // Si es un disco nuevo, le corresponde la siguiente letra
    if (diskIndex == -1) diskIndex = knownCount;

    char letter = (char)('A' + diskIndex);

    // 3. Contar cuántas particiones tiene ya montadas este disco
    int number = 1;
    for (int i = 0; i < MAX_MOUNTED; i++) {
        if (partitions[i].used &&
            std::strncmp(partitions[i].path, diskPath, MP_PATH_LEN) == 0)
            number++;
    }

    // 4. Construir el ID: carnet + número + letra
    //    ej: "02" + "1" + 'A' = "021A"
    std::snprintf(outId, MP_ID_LEN, "%s%d%c", carnet, number, letter);
}

// ---- findById -------------------------------------------------
const MountedPartition* findById(const char* id) {
    for (int i = 0; i < MAX_MOUNTED; i++) {
        if (partitions[i].used &&
            std::strncmp(partitions[i].id, id, MP_ID_LEN) == 0)
            return &partitions[i];
    }
    return nullptr;
}

// ---- add ------------------------------------------------------
bool add(const char* id, const char* path, const char* name) {
    if (count >= MAX_MOUNTED) return false;

    // Buscar la primera ranura libre
    for (int i = 0; i < MAX_MOUNTED; i++) {
        if (!partitions[i].used) {
            std::strncpy(partitions[i].id,   id,   MP_ID_LEN   - 1);
            std::strncpy(partitions[i].path, path, MP_PATH_LEN - 1);
            std::strncpy(partitions[i].name, name, MP_NAME_LEN - 1);
            partitions[i].id  [MP_ID_LEN   - 1] = '\0';
            partitions[i].path[MP_PATH_LEN - 1] = '\0';
            partitions[i].name[MP_NAME_LEN - 1] = '\0';
            partitions[i].used = true;
            count++;
            return true;
        }
    }
    return false;
}

} // namespace MountedList