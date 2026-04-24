#include "../include/SessionManager.h"

namespace SessionManager {

Session current;

bool isActive() { return current.active; }

void login(const std::string& user, int uid, int gid,
           const std::string& id) {
    current.active = true;
    current.user   = user;
    current.uid    = uid;
    current.gid    = gid;
    current.id     = id;
}

void logout() {
    current = Session{};
}

bool isRoot() {
    return current.active && current.user == "root";
}

} // namespace SessionManager
