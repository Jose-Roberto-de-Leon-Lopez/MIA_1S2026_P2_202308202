#include "../../include/commands/Mkdisk.h"
#include "../../include/Structs.h"
#include "../../include/Utilities.h"
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <vector>
#include <fstream>

std::string cmdMkdisk(int size, const std::string& fit,
                      const std::string& unit, const std::string& path) {

    // --- Validaciones ---
    if (size <= 0)
        return "Error: -size debe ser mayor a 0";
    if (fit != "bf" && fit != "ff" && fit != "wf")
        return "Error: -fit debe ser BF, FF o WF";
    if (unit != "k" && unit != "m")
        return "Error: -unit debe ser K o M";
    if (path.empty())
        return "Error: -path es obligatorio";

    // --- Convertir tamaño a bytes ---
    int sizeBytes = size;
    if (unit == "k") sizeBytes *= 1024;
    else             sizeBytes *= 1024 * 1024;

    // --- Crear archivo y carpetas padres ---
    if (!Utilities::CreateFile(path))
        return "Error: no se pudo crear el archivo en " + path;

    // Abrir para escritura binaria (truncar si existe)
    std::fstream file(path, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!file.is_open())
        return "Error: no se pudo abrir " + path;

    // --- Rellenar con ceros en bloques de 1024 bytes ---
    std::vector<char> zeros(1024, 0);
    int blocks = sizeBytes / 1024;
    int rem    = sizeBytes % 1024;
    for (int i = 0; i < blocks; i++)
        file.write(zeros.data(), 1024);
    if (rem > 0)
        file.write(zeros.data(), rem);

    // --- Construir MBR ---
    MBR mbr{};
    mbr.mbr_tamano         = sizeBytes;
    mbr.mbr_fecha_creacion = time(nullptr);
    mbr.mbr_dsk_signature  = rand();
    mbr.dsk_fit[0]         = (char)toupper(fit[0]); // 'B','F','W'

    // Inicializar particiones como vacías
    for (int i = 0; i < 4; i++) {
        mbr.mbr_partitions[i].part_status[0] = '0';
        mbr.mbr_partitions[i].part_type[0]   = 'P';
        mbr.mbr_partitions[i].part_fit[0]    = 'F';
        mbr.mbr_partitions[i].part_start     = -1;
        mbr.mbr_partitions[i].part_s         = -1;
        mbr.mbr_partitions[i].part_correlative = -1;
        std::memset(mbr.mbr_partitions[i].part_name, 0, 16);
        std::memset(mbr.mbr_partitions[i].part_id,   0, 4);
    }

    // --- Escribir MBR en byte 0 ---
    file.seekp(0);
    file.write(reinterpret_cast<char*>(&mbr), sizeof(MBR));
    file.flush();
    file.close();

    return "MKDISK: disco creado exitosamente en " + path +
           " (" + std::to_string(sizeBytes) + " bytes)";
}
