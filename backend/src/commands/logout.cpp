#include <cstring>
#include "../../include/commands/Logout.h"
#include "../../include/SessionManager.h"

std::string cmdLogout() {
    if (!SessionManager::isActive())
        return "Error: no hay sesión activa";
    std::string user = SessionManager::current.user;
    SessionManager::logout();
    return "LOGOUT: sesión de " + user + " cerrada";
}
