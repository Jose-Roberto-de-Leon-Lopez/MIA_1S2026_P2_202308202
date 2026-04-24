#pragma once
#include <string>

// ============================================================
//  Sesión activa en RAM
//  Solo puede haber una sesión a la vez (según el enunciado)
// ============================================================
struct Session {
    bool        active = false;
    std::string user;       // nombre de usuario
    std::string id;         // ID de la partición montada ej: "021A"
    int         uid = 0;
    int         gid = 0;
};

namespace SessionManager {
    extern Session current;

    bool isActive();
    void login (const std::string& user, int uid, int gid,
                const std::string& id);
    void logout();
    bool isRoot();
}
