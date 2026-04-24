#include <algorithm>
#include "../../include/commands/Fdisk.h"
#include "../../include/Structs.h"
#include "../../include/Utilities.h"
#include <cstring>
#include <fstream>
#include <vector>

// ============================================================
//  Helpers internos
// ============================================================

// Devuelve el espacio libre entre particiones existentes (gaps).
// Cada gap: {start, size}
static std::vector<std::pair<int32_t,int32_t>>
getFreeGaps(const MBR& mbr) {
    // Recopilar particiones existentes ordenadas por start
    std::vector<std::pair<int32_t,int32_t>> used; // {start, end}
    for (int i = 0; i < 4; i++) {
        if (mbr.mbr_partitions[i].part_start != -1) {
            int32_t s = mbr.mbr_partitions[i].part_start;
            int32_t e = s + mbr.mbr_partitions[i].part_s;
            used.push_back({s, e});
        }
    }
    // Ordenar por start
    std::sort(used.begin(), used.end());

    std::vector<std::pair<int32_t,int32_t>> gaps;
    int32_t cursor = (int32_t)sizeof(MBR);

    for (auto& u : used) {
        if (u.first > cursor)
            gaps.push_back({cursor, u.first - cursor});
        cursor = u.second;
    }
    // Espacio al final
    if (cursor < mbr.mbr_tamano)
        gaps.push_back({cursor, mbr.mbr_tamano - cursor});

    return gaps;
}

// Algoritmos de ajuste — devuelven el byte de inicio o -1 si no cabe
static int32_t firstFit(const std::vector<std::pair<int32_t,int32_t>>& gaps,
                        int32_t needed) {
    for (auto& g : gaps)
        if (g.second >= needed) return g.first;
    return -1;
}

static int32_t bestFit(const std::vector<std::pair<int32_t,int32_t>>& gaps,
                       int32_t needed) {
    int32_t bestStart = -1, bestSize = INT32_MAX;
    for (auto& g : gaps)
        if (g.second >= needed && g.second < bestSize) {
            bestSize  = g.second;
            bestStart = g.first;
        }
    return bestStart;
}

static int32_t worstFit(const std::vector<std::pair<int32_t,int32_t>>& gaps,
                        int32_t needed) {
    int32_t worstStart = -1, worstSize = -1;
    for (auto& g : gaps)
        if (g.second >= needed && g.second > worstSize) {
            worstSize  = g.second;
            worstStart = g.first;
        }
    return worstStart;
}

// ============================================================
//  Partición primaria o extendida
// ============================================================
static std::string createPrimaryOrExtended(std::fstream& file, MBR& mbr,
                                           int32_t sizeBytes, char type,
                                           char fit, const std::string& name) {
    // Contar particiones existentes
    int count = 0;
    bool hasExtended = false;
    int  freeSlot = -1;
    for (int i = 0; i < 4; i++) {
        if (mbr.mbr_partitions[i].part_start == -1) {
            if (freeSlot == -1) freeSlot = i;
        } else {
            count++;
            if (mbr.mbr_partitions[i].part_type[0] == 'E')
                hasExtended = true;
        }
    }
    if (count >= 4)
        return "Error: ya existen 4 particiones (máximo permitido)";
    if (type == 'E' && hasExtended)
        return "Error: ya existe una partición extendida en este disco";
    if (freeSlot == -1)
        return "Error: no hay slots libres en el MBR";

    // Buscar espacio con el algoritmo de fit
    auto gaps = getFreeGaps(mbr);
    int32_t startPos = -1;
    if      (fit == 'B') startPos = bestFit (gaps, sizeBytes);
    else if (fit == 'W') startPos = worstFit(gaps, sizeBytes);
    else                 startPos = firstFit(gaps, sizeBytes);

    if (startPos == -1)
        return "Error: no hay espacio suficiente en el disco para " +
               std::to_string(sizeBytes) + " bytes";

    // Llenar slot
    Partition& p = mbr.mbr_partitions[freeSlot];
    p.part_status[0] = '0';
    p.part_type[0]   = type;
    p.part_fit[0]    = fit;
    p.part_start     = startPos;
    p.part_s         = sizeBytes;
    p.part_correlative = -1;
    std::memset(p.part_name, 0, 16);
    std::strncpy(p.part_name, name.c_str(), 15);
    std::memset(p.part_id, 0, 4);

    // Si es extendida, escribir primer EBR vacío al inicio de su espacio
    if (type == 'E') {
        EBR ebr{};
        ebr.part_mount[0] = '0';
        ebr.part_fit[0]   = fit;
        ebr.part_start    = startPos + (int32_t)sizeof(EBR);
        ebr.part_s        = 0;
        ebr.part_next     = -1;
        std::memset(ebr.part_name, 0, 16);
        file.seekp(startPos);
        file.write(reinterpret_cast<char*>(&ebr), sizeof(EBR));
    }

    // Escribir MBR actualizado
    file.seekp(0);
    file.write(reinterpret_cast<char*>(&mbr), sizeof(MBR));
    file.flush();

    std::string typeStr = (type == 'P') ? "Primaria" : "Extendida";
    return "FDISK: partición " + typeStr + " '" + name +
           "' creada en byte " + std::to_string(startPos) +
           " (" + std::to_string(sizeBytes) + " bytes)";
}

// ============================================================
//  Partición lógica (dentro de la extendida)
// ============================================================
static std::string createLogical(std::fstream& file, MBR& mbr,
                                 int32_t sizeBytes, char fit,
                                 const std::string& name) {
    // Buscar la partición extendida
    Partition* ext = nullptr;
    for (int i = 0; i < 4; i++)
        if (mbr.mbr_partitions[i].part_start != -1 &&
            mbr.mbr_partitions[i].part_type[0] == 'E') {
            ext = &mbr.mbr_partitions[i];
            break;
        }
    if (!ext)
        return "Error: no existe partición extendida en este disco";

    int32_t extStart = ext->part_start;
    int32_t extEnd   = extStart + ext->part_s;

    // Recorrer la cadena de EBRs
    int32_t  ebrPos  = extStart;
    int32_t  prevEbrPos = -1;
    EBR      lastEbr{};

    while (true) {
        EBR ebr{};
        file.seekg(ebrPos);
        file.read(reinterpret_cast<char*>(&ebr), sizeof(EBR));

        // ¿Tiene lógica asignada?
        if (ebr.part_s > 0) {
            // Hay una lógica aquí, seguir al siguiente EBR
            if (ebr.part_next == -1) {
                // Este es el último, aquí vamos a agregar
                prevEbrPos = ebrPos;
                lastEbr    = ebr;
                break;
            }
            ebrPos = ebr.part_next;
        } else {
            // EBR vacío (el primero al crear la extendida)
            prevEbrPos = -1;
            lastEbr    = ebr;
            break;
        }
    }

    // Calcular dónde colocar el nuevo EBR y la nueva lógica
    int32_t newEbrPos;
    if (prevEbrPos == -1) {
        // Primer lógico — usar el EBR vacío que ya existe en extStart
        newEbrPos = extStart;
    } else {
        // Nuevo EBR va después del fin del último lógico
        int32_t lastLogicEnd = lastEbr.part_start + lastEbr.part_s;
        newEbrPos = lastLogicEnd;
    }

    // Verificar que cabe dentro de la extendida
    int32_t needed = (int32_t)sizeof(EBR) + sizeBytes;
    if (newEbrPos + needed > extEnd)
        return "Error: no hay espacio en la partición extendida para " +
               std::to_string(sizeBytes) + " bytes";

    // Escribir nuevo EBR
    EBR newEbr{};
    newEbr.part_mount[0] = '0';
    newEbr.part_fit[0]   = fit;
    newEbr.part_start    = newEbrPos + (int32_t)sizeof(EBR);
    newEbr.part_s        = sizeBytes;
    newEbr.part_next     = -1;
    std::memset(newEbr.part_name, 0, 16);
    std::strncpy(newEbr.part_name, name.c_str(), 15);

    file.seekp(newEbrPos);
    file.write(reinterpret_cast<char*>(&newEbr), sizeof(EBR));

    // Actualizar part_next del EBR anterior si existe
    if (prevEbrPos != -1) {
        lastEbr.part_next = newEbrPos;
        file.seekp(prevEbrPos);
        file.write(reinterpret_cast<char*>(&lastEbr), sizeof(EBR));
    }

    file.flush();
    return "FDISK: partición Lógica '" + name +
           "' creada en byte " + std::to_string(newEbr.part_start) +
           " (" + std::to_string(sizeBytes) + " bytes)";
}

// ============================================================
//  Función principal
// ============================================================
std::string cmdFdisk(int size, const std::string& unit,
                     const std::string& path, const std::string& type,
                     const std::string& fit,  const std::string& name) {

    // --- Validaciones ---
    if (size <= 0)   return "Error: -size debe ser mayor a 0";
    if (path.empty()) return "Error: -path es obligatorio";
    if (name.empty()) return "Error: -name es obligatorio";

    if (unit != "b" && unit != "k" && unit != "m")
        return "Error: -unit debe ser B, K o M";
    if (type != "p" && type != "e" && type != "l")
        return "Error: -type debe ser P, E o L";
    if (fit != "bf" && fit != "ff" && fit != "wf")
        return "Error: -fit debe ser BF, FF o WF";

    // --- Convertir tamaño a bytes ---
    int32_t sizeBytes = size;
    if      (unit == "k") sizeBytes *= 1024;
    else if (unit == "m") sizeBytes *= 1024 * 1024;

    // --- Abrir disco ---
    auto file = Utilities::OpenFile(path);
    if (!file.is_open())
        return "Error: no se pudo abrir " + path;

    // --- Leer MBR ---
    MBR mbr{};
    file.seekg(0);
    file.read(reinterpret_cast<char*>(&mbr), sizeof(MBR));

    // --- Extraer fit char ---
    char fitChar = (char)toupper(fit[0]); // 'B','F','W'

    // --- Delegar según tipo ---
    std::string result;
    if (type == "p" || type == "e")
        result = createPrimaryOrExtended(file, mbr,
                     sizeBytes, (char)toupper(type[0]), fitChar, name);
    else
        result = createLogical(file, mbr, sizeBytes, fitChar, name);

    file.close();
    return result;
}
