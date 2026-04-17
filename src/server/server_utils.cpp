#include "server_utils.h"

// ============================================================================
// HELPERS
// ============================================================================

std::string current_timestamp_iso8601() {
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    std::tm tm_now;
#ifdef _WIN32
    localtime_s(&tm_now, &time_t_now);
#else
    localtime_r(&time_t_now, &tm_now);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tm_now, "%Y-%m-%dT%H:%M:%SZ");
    return oss.str();
}

std::string make_message(const char* type, const json& payload, const json& requestId) {
    json j;
    j["type"]      = type;
    j["requestId"] = requestId;
    j["timestamp"] = current_timestamp_iso8601();
    j["payload"]   = payload;
    return j.dump();
}

// Hachage FNV-1a 64-bit — pas besoin d'OpenSSL, pur C++17
// Les mots de passe ne sont JAMAIS stockés en clair
std::string hash_password(const std::string& password) {
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : password) {
        hash ^= c;
        hash *= 1099511628211ULL;
    }
    std::ostringstream oss;
    oss << std::hex << std::setw(16) << std::setfill('0') << hash;
    return oss.str();
}

// Username : 3-15 chars, alphanumérique + underscore, insensible à la casse
bool validate_username(const std::string& username) {
    if (username.size() < 3 || username.size() > 15) return false;
    for (char c : username) {
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') return false;
    }
    return true;
}

// Password : min 4 chars, pas de caractères de contrôle
bool validate_password(const std::string& password) {
    if (password.size() < 4) return false;
    for (char c : password) {
        if (std::iscntrl(static_cast<unsigned char>(c))) return false;
    }
    return true;
}

bool is_valid_project_role(const std::string& role) {
    return role == "owner" || role == "editor" || role == "viewer";
}

bool can_edit_project_content(const std::string& role) {
    return role == "owner" || role == "editor";
}

bool can_manage_permissions(const std::string& role) {
    return role == "owner";
}
