#pragma once
#include <fstream>
#include "Structs.h"

// ============================================================
//  UsersHelper — leer y escribir users.txt via EXT2
//  SIN estructuras STL (sin std::vector, sin std::list, etc.)
// ============================================================

// Longitudes máximas de los campos de un usuario/grupo
static const int UE_NAME_LEN  = 12;  // nombre de grupo o usuario (máx 10 + '\0' + margen)
static const int UE_PASS_LEN  = 12;  // contraseña (máx 10 + '\0' + margen)
static const int UE_GROUP_LEN = 12;  // nombre del grupo al que pertenece el usuario

// Máximo de entradas (usuarios + grupos) en un users.txt
static const int MAX_USER_ENTRIES = 64;

struct UserEntry {
    int  id;                    // 0 = eliminado
    char type;                  // 'G' = grupo, 'U' = usuario
    char group[UE_GROUP_LEN];   // grupo al que pertenece (solo usuarios)
    char name [UE_NAME_LEN];    // nombre del grupo o del usuario
    char password[UE_PASS_LEN]; // contraseña (solo usuarios)
};

// Tabla de entradas parseadas — se rellena con parseUsers y se
// consulta con findUser / findGroup.  Se pasa por referencia a
// todas las funciones para evitar dinámicos.
struct UserTable {
    UserEntry entries[MAX_USER_ENTRIES];
    int       count;   // número de entradas válidas
};

namespace UsersHelper {

    // Lee users.txt completo como string desde el sistema EXT2
    std::string readUsersFile(std::fstream& file, const SuperBlock& sb);

    // Escribe users.txt completo como string en el sistema EXT2
    bool writeUsersFile(std::fstream& file, SuperBlock& sb,
                        int32_t partStart, const std::string& content);

    // Parsea el contenido de users.txt y rellena la tabla
    void parseUsers(const std::string& content, UserTable& table);

    // Serializa la tabla de vuelta a string
    std::string serializeUsers(const UserTable& table);

    // Busca un usuario por nombre (ignora los con id=0)
    // Devuelve puntero a la entrada dentro de table, o nullptr
    const UserEntry* findUser(const UserTable& table, const std::string& name);

    // Busca un grupo por nombre (ignora los con id=0)
    const UserEntry* findGroup(const UserTable& table, const std::string& name);

    // Calcula el siguiente ID disponible
    int nextId(const UserTable& table);

} // namespace UsersHelper