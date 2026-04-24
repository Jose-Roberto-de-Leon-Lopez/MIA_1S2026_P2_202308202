#include "../../include/commands/Mount.h"
#include "../../include/Structs.h"
#include "../../include/Utilities.h"
#include "../../include/MountedList.h"
#include <cstring>
#include <string>

// ============================================================
//  MOUNT
// ============================================================
std::string cmdMount(const std::string& path, const std::string& name) {

    if (path.empty()) return "Error: -path es obligatorio";
    if (name.empty()) return "Error: -name es obligatorio";

    auto file = Utilities::OpenFile(path);
    if (!file.is_open())
        return "Error: no se pudo abrir " + path;

    // Leer MBR
    MBR mbr{};
    file.seekg(0);
    file.read(reinterpret_cast<char*>(&mbr), sizeof(MBR));

    // Buscar la partición por nombre (solo primarias, según el enunciado)
    int idx = -1;
    for (int i = 0; i < 4; i++) {
        if (mbr.mbr_partitions[i].part_start == -1) continue;
        if (mbr.mbr_partitions[i].part_type[0] != 'P') continue;
        char pname[17] = {0};
        std::strncpy(pname, mbr.mbr_partitions[i].part_name, 16);
        if (name == pname) { idx = i; break; }
    }
    if (idx == -1) {
        file.close();
        return "Error: no se encontro particion primaria '" + name + "' en " + path;
    }

    // Verificar que no esté ya montada
    if (mbr.mbr_partitions[idx].part_status[0] == '1') {
        file.close();
        return "Error: la particion '" + name + "' ya esta montada";
    }

    // Generar ID usando la nueva API (sin STL)
    char newId[MP_ID_LEN] = {0};
    MountedList::generateId(path.c_str(), newId);

    // Calcular correlativo: cuántas particiones de este disco ya montadas + 1
    int corr = 0;
    for (int i = 0; i < MAX_MOUNTED; i++) {
        if (MountedList::partitions[i].used &&
            std::strncmp(MountedList::partitions[i].path,
                         path.c_str(), MP_PATH_LEN) == 0)
            corr++;
    }

    // Actualizar partición en disco
    mbr.mbr_partitions[idx].part_status[0]  = '1';
    mbr.mbr_partitions[idx].part_correlative = corr + 1;
    std::memset(mbr.mbr_partitions[idx].part_id, 0, 4);
    std::strncpy(mbr.mbr_partitions[idx].part_id, newId, 4);

    file.seekp(0);
    file.write(reinterpret_cast<char*>(&mbr), sizeof(MBR));
    file.flush();
    file.close();

    // Registrar en RAM (sin STL)
    if (!MountedList::add(newId, path.c_str(), name.c_str()))
        return "Error: se alcanzo el limite maximo de particiones montadas";

    return std::string("MOUNT: particion '") + name +
           "' montada con ID " + newId;
}

// ============================================================
//  MOUNTED
// ============================================================
std::string cmdMounted() {
    if (MountedList::count == 0)
        return "No hay particiones montadas";

    std::string out = "Particiones montadas:\n";
    for (int i = 0; i < MAX_MOUNTED; i++) {
        if (!MountedList::partitions[i].used) continue;
        out += "  ID: ";
        out += MountedList::partitions[i].id;
        out += " | Disco: ";
        out += MountedList::partitions[i].path;
        out += " | Particion: ";
        out += MountedList::partitions[i].name;
        out += "\n";
    }
    if (!out.empty() && out.back() == '\n')
        out.pop_back();
    return out;
}