#include <iostream>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <numeric>
#include <ctime>

#include <thread>
#include <mutex>
#include <atomic>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <memory>
#include <string>
#include <algorithm>
#include <cctype>
#include <cmath>

#include <sqlite3.h>
#include <nlohmann/json.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/websocket.hpp>
#include <boost/asio/ip/tcp.hpp>

#include <boost/random/random_device.hpp>
#include <boost/random/uniform_int_distribution.hpp>


namespace asio = boost::asio;
namespace beast = boost::beast;
namespace ws = beast::websocket;
using tcp = asio::ip::tcp;
using json = nlohmann::json;
using ConnId = std::uint64_t;

// ============================================================================
// HELPERS
// ============================================================================

static std::string current_timestamp_iso8601() {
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

static std::string make_message(const char* type, const json& payload, const json& requestId = nullptr) {
    json j;
    j["type"]      = type;
    j["requestId"] = requestId;
    j["timestamp"] = current_timestamp_iso8601();
    j["payload"]   = payload;
    return j.dump();
}

// Hachage FNV-1a 64-bit — pas besoin d'OpenSSL, pur C++17
// Les mots de passe ne sont JAMAIS stockés en clair
static std::string hash_password(const std::string& password) {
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
static bool validate_username(const std::string& username) {
    if (username.size() < 3 || username.size() > 15) return false;
    for (char c : username) {
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') return false;
    }
    return true;
}

// Password : min 4 chars, pas de caractères de contrôle
static bool validate_password(const std::string& password) {
    if (password.size() < 4) return false;
    for (char c : password) {
        if (std::iscntrl(static_cast<unsigned char>(c))) return false;
    }
    return true;
}

struct ProjectMetaData {
    int id = -1;
    std::string name;
    std::string role;
    int mapWidthPx = 1500;
    int mapHeightPx = 1500;
    int scaleMeters = 1;
    int scalePixels = 1;
    double metersPerPixel = 1.0;
};

struct ChatMessage {
    int userId;
    std::string content;
    std::string time;
};

void to_json(nlohmann::json& j, const ProjectMetaData& p) {
    j = nlohmann::json{ 
        {"id", p.id}, 
        {"name", p.name},
        {"role", p.role},
        {"mapWidthPx", p.mapWidthPx},
        {"mapHeightPx", p.mapHeightPx},
        {"scaleMeters", p.scaleMeters},
        {"scalePixels", p.scalePixels},
        {"metersPerPixel", p.metersPerPixel} 
    };
}

void to_json(nlohmann::json& j, const ChatMessage& c) {
    j = nlohmann::json{
        {"userId", c.userId},
        {"content", c.content},
        {"time", c.time}
    };
}

struct ProjectMemberInfo {
    int userId;
    std::string username;
    std::string role;
};



void to_json(nlohmann::json& j, const ProjectMemberInfo& m) {
    j = nlohmann::json{
        {"userId", m.userId},
        {"username", m.username},
        {"role", m.role}
    };
}


static bool is_valid_project_role(const std::string& role) {
    return role == "owner" || role == "editor" || role == "viewer";
}


static bool can_manage_permissions(const std::string& role) {
    return role == "owner";
}

// ============================================================================
// DATABASE MANAGER (SQLite)
// ============================================================================

class DatabaseManager {
private:
    sqlite3* db = nullptr;
    std::mutex db_mutex;

    bool exec_sql(const char* sql) {
        char* err_msg = nullptr;
        int rc = sqlite3_exec(db, sql, nullptr, nullptr, &err_msg);
        if (rc != SQLITE_OK) {
            std::cerr << "SQL error: " << err_msg << "\n";
            sqlite3_free(err_msg);
            return false;
        }
        return true;
    }

    bool column_exists_unlocked(const char* table, const char* column) {
        if (!db) return false;

        const std::string sql = std::string("PRAGMA table_info(") + table + ");";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
            return false;
        }

        bool found = false;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            const unsigned char* nameText = sqlite3_column_text(stmt, 1);
            if (nameText && std::string(column) == std::string(reinterpret_cast<const char*>(nameText))) {
                found = true;
                break;
            }
        }

        sqlite3_finalize(stmt);
        return found;
    }

public:
    DatabaseManager(const std::string& db_path) {
        int rc = sqlite3_open(db_path.c_str(), &db);
        if (rc != SQLITE_OK) {
            std::cerr << "Cannot open database: " << sqlite3_errmsg(db) << "\n";
            db = nullptr;
            return;
        }
        std::cout << "SQLite database opened: " << db_path << "\n";
        init_tables();
    }

    ~DatabaseManager() {
        if (db) {
            sqlite3_close(db);
            std::cout << "SQLite database closed.\n";
        }
    }

    void init_tables() {
        std::lock_guard<std::mutex> lock(db_mutex);
        exec_sql(
            "CREATE TABLE IF NOT EXISTS users ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " username TEXT UNIQUE COLLATE NOCASE,"
            " password TEXT NOT NULL"
            ");"
        );
        exec_sql(
            "CREATE TABLE IF NOT EXISTS projects ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " name TEXT NOT NULL,"
            " meters_per_pixel REAL NOT NULL DEFAULT 1.0,"
            " base_width_px INTEGER NOT NULL DEFAULT 1500,"
            " base_height_px INTEGER NOT NULL DEFAULT 1500,"
            " scale_meters INTEGER NOT NULL DEFAULT 1,"
            " scale_pixels INTEGER NOT NULL DEFAULT 1"
            ");"
        );
        if (!column_exists_unlocked("projects", "meters_per_pixel")) {
            exec_sql("ALTER TABLE projects ADD COLUMN meters_per_pixel REAL NOT NULL DEFAULT 1.0;");
        }
        if (!column_exists_unlocked("projects", "base_width_px")) {
            exec_sql("ALTER TABLE projects ADD COLUMN base_width_px INTEGER NOT NULL DEFAULT 1500;");
        }
        if (!column_exists_unlocked("projects", "base_height_px")) {
            exec_sql("ALTER TABLE projects ADD COLUMN base_height_px INTEGER NOT NULL DEFAULT 1500;");
        }
        if (!column_exists_unlocked("projects", "scale_meters")) {
            exec_sql("ALTER TABLE projects ADD COLUMN scale_meters INTEGER NOT NULL DEFAULT 1;");
        }
        if (!column_exists_unlocked("projects", "scale_pixels")) {
            exec_sql("ALTER TABLE projects ADD COLUMN scale_pixels INTEGER NOT NULL DEFAULT 1;");
        }
        exec_sql(
            "CREATE TABLE IF NOT EXISTS project_members ("
            " project_id INTEGER NOT NULL,"
            " user_id INTEGER NOT NULL,"
            " role TEXT NOT NULL,"
            " PRIMARY KEY (project_id, user_id),"
            " FOREIGN KEY (project_id) REFERENCES projects(id)"
            " ON DELETE CASCADE"
            ");"
        ); 
        exec_sql(
            "CREATE TABLE IF NOT EXISTS events ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " project_id TEXT NOT NULL,"
            " layer_id TEXT,"
            " event_type TEXT NOT NULL,"
            " payload TEXT NOT NULL,"
            " server_seq INTEGER NOT NULL,"
            " timestamp TEXT NOT NULL"
            ");"
        );
        exec_sql(
            "CREATE TABLE IF NOT EXISTS share_code ("
            " code TEXT PRIMARY KEY UNIQUE NOT NULL,"
            " project_id INTEGER NOT NULL,"
            " role TEXT NOT NULL,"
            " used BOOLEAN DEFAULT 0"
            ");"
        );
        exec_sql(
            "CREATE TABLE IF NOT EXISTS chat_message ("
            " user_id INTEGER,"
            " project_id INTEGER NOT NULL,"
            " message TEXT NOT NULL,"
            " time TEXT NOT NULL"
            ");"
        );
        exec_sql("CREATE INDEX IF NOT EXISTS idx_project ON events(project_id);");
        exec_sql("CREATE INDEX IF NOT EXISTS idx_seq    ON events(server_seq);");
        std::cout << " Tables initialized.\n";
    }

    void save_event(const std::string& project_id,
                    const std::string& layer_id,
                    const std::string& event_type,
                    const std::string& payload_json,
                    uint64_t server_seq,
                    const std::string& timestamp) {
        std::lock_guard<std::mutex> lock(db_mutex);
        if (!db) return;

        const char* sql =
            "INSERT INTO events (project_id, layer_id, event_type, payload, server_seq, timestamp) "
            "VALUES (?, ?, ?, ?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            std::cerr << "Failed to prepare statement: " << sqlite3_errmsg(db) << "\n";
            return;
        }
        sqlite3_bind_text (stmt, 1, project_id.c_str(),   -1, SQLITE_TRANSIENT);
        sqlite3_bind_text (stmt, 2, layer_id.c_str(),     -1, SQLITE_TRANSIENT);
        sqlite3_bind_text (stmt, 3, event_type.c_str(),   -1, SQLITE_TRANSIENT);
        sqlite3_bind_text (stmt, 4, payload_json.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 5, server_seq);
        sqlite3_bind_text (stmt, 6, timestamp.c_str(),    -1, SQLITE_TRANSIENT);

        if (sqlite3_step(stmt) != SQLITE_DONE)
            std::cerr << "Failed to insert event: " << sqlite3_errmsg(db) << "\n";

        sqlite3_finalize(stmt);
    }

    std::vector<json> load_events(const std::string& project_id, uint64_t after_seq = 0) {
        std::lock_guard<std::mutex> lock(db_mutex);
        std::vector<json> events;
        if (!db) return events;

        const char* sql =
            "SELECT event_type, payload, server_seq, timestamp FROM events "
            "WHERE project_id = ? AND server_seq > ? ORDER BY server_seq ASC;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            std::cerr << "Failed to prepare SELECT: " << sqlite3_errmsg(db) << "\n";
            return events;
        }
        sqlite3_bind_text (stmt, 1, project_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 2, after_seq);

        while (sqlite3_step(stmt) == SQLITE_ROW) {
            json evt;
            evt["type"]      = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
            std::string ps   = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            evt["payload"]   = json::parse(ps);
            evt["serverSeq"] = sqlite3_column_int64(stmt, 2);
            evt["timestamp"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
            events.push_back(evt);
        }
        sqlite3_finalize(stmt);
        return events;
    }

    int count_events(const std::string& project_id) {
        std::lock_guard<std::mutex> lock(db_mutex);
        if (!db) return 0;
        const char* sql = "SELECT COUNT(*) FROM events WHERE project_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return 0;
        sqlite3_bind_text(stmt, 1, project_id.c_str(), -1, SQLITE_TRANSIENT);
        int count = 0;
        if (sqlite3_step(stmt) == SQLITE_ROW) count = sqlite3_column_int(stmt, 0);
        sqlite3_finalize(stmt);
        return count;
    }

    uint64_t get_max_server_seq(const std::string& project_id) {
        std::lock_guard<std::mutex> lock(db_mutex);
        if (!db) return 0;
        const char* sql = "SELECT MAX(server_seq) FROM events WHERE project_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            std::cerr << "Failed to prepare MAX query: " << sqlite3_errmsg(db) << "\n";
            return 0;
        }
        sqlite3_bind_text(stmt, 1, project_id.c_str(), -1, SQLITE_TRANSIENT);
        uint64_t max_seq = 0;
        if (sqlite3_step(stmt) == SQLITE_ROW)
            if (sqlite3_column_type(stmt, 0) != SQLITE_NULL)
                max_seq = sqlite3_column_int64(stmt, 0);
        sqlite3_finalize(stmt);
        return max_seq;
    }

    // Retourne id > 0 si ok, -2 si username déjà pris, -1 si erreur interne
    int signup_user(const std::string& username, const std::string& password) {
        std::lock_guard<std::mutex> lock(db_mutex);
        const char* sql = "INSERT INTO users(username, password) VALUES (?, ?);";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return -1;

        std::string hashed = hash_password(password);
        sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, hashed.c_str(),   -1, SQLITE_TRANSIENT);

        int result = -1;
        int rc = sqlite3_step(stmt);
        if      (rc == SQLITE_DONE)       result = (int)sqlite3_last_insert_rowid(db);
        else if (rc == SQLITE_CONSTRAINT) result = -2;
        sqlite3_finalize(stmt);
        return result;
    }

    // Retourne id > 0 si ok, -1 si identifiants incorrects
    int login_user(const std::string& username, const std::string& password) {
        std::lock_guard<std::mutex> lock(db_mutex);
        const char* sql = "SELECT id FROM users WHERE username = ? AND password = ?;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return -1;

        std::string hashed = hash_password(password);
        sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, hashed.c_str(),   -1, SQLITE_TRANSIENT);

        int id = -1;
        if (sqlite3_step(stmt) == SQLITE_ROW) id = sqlite3_column_int(stmt, 0);
        sqlite3_finalize(stmt);
        return id;
    }

    // Retourne l'Id du projet > 0 si réussi
    int create_project(const std::string& name, int creatorId, int mapWidthPx, int mapHeightPx, int scaleMeters, int scalePixels, double metersPerPixel) {
        std::lock_guard<std::mutex> lock(db_mutex);
        if (name.empty() || mapWidthPx <= 0 || mapHeightPx <= 0 || scaleMeters <= 0 || scalePixels <= 0) return -1;

        // Utilise une transaction pour tout annuler en cas d'erreur
        exec_sql("BEGIN TRANSACTION;");
        
        // Premier Insert du nom du projet dans la table projects
        const char* sql1 = "INSERT INTO projects(name, meters_per_pixel, base_width_px, base_height_px, scale_meters, scale_pixels) VALUES (?, ?, ?, ?, ?, ?);";
        sqlite3_stmt* stmt1 = nullptr;
        if (sqlite3_prepare_v2(db, sql1, -1, &stmt1, nullptr) != SQLITE_OK) {
            exec_sql("ROLLBACK;");
            return -1;
        }
        sqlite3_bind_text(stmt1, 1, name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_double(stmt1, 2, metersPerPixel);
        sqlite3_bind_int(stmt1, 3, mapWidthPx);
        sqlite3_bind_int(stmt1, 4, mapHeightPx);
        sqlite3_bind_int(stmt1, 5, scaleMeters);
        sqlite3_bind_int(stmt1, 6, scalePixels);
        
        if (sqlite3_step(stmt1) != SQLITE_DONE) {
            sqlite3_finalize(stmt1);
            exec_sql("ROLLBACK;");
            return -1;
        }
        
        int projectId = (int)sqlite3_last_insert_rowid(db);
        sqlite3_finalize(stmt1);

        // 2eme insert du createur dans la table project_members
        const char* sql2 = "INSERT INTO project_members(project_id, user_id, role) VALUES (?, ?, 'owner');";
        sqlite3_stmt* stmt2 = nullptr;
        if (sqlite3_prepare_v2(db, sql2, -1, &stmt2, nullptr) != SQLITE_OK) {
            exec_sql("ROLLBACK;");
            return -1;
        }
        sqlite3_bind_int(stmt2, 1, projectId);
        sqlite3_bind_int(stmt2, 2, creatorId);

        if (sqlite3_step(stmt2) != SQLITE_DONE) {
            sqlite3_finalize(stmt2);
            exec_sql("ROLLBACK;");
            return -1;
        }

        sqlite3_finalize(stmt2);

        // ON rend les 2 insert permanents
        exec_sql("COMMIT;");
        
        return projectId;
    }

    int duplicate_project(int sourceProjectId, int newOwnerUserId) {
        std::lock_guard<std::mutex> lock(db_mutex);
        if (!db || sourceProjectId <= 0 || newOwnerUserId <= 0) return -1;

        exec_sql("BEGIN TRANSACTION;");

        // 1) Lire les métadonnées du projet source
        const char* sqlSelectProject =
            "SELECT name, meters_per_pixel, base_width_px, base_height_px, scale_meters, scale_pixels "
            "FROM projects WHERE id = ?;";

        sqlite3_stmt* stmtSelectProject = nullptr;
        if (sqlite3_prepare_v2(db, sqlSelectProject, -1, &stmtSelectProject, nullptr) != SQLITE_OK) {
            exec_sql("ROLLBACK;");
            return -1;
        }

        sqlite3_bind_int(stmtSelectProject, 1, sourceProjectId);

        std::string sourceName;
        double metersPerPixel = 1.0;
        int mapWidthPx = 1500;
        int mapHeightPx = 1500;
        int scaleMeters = 1;
        int scalePixels = 1;

        if (sqlite3_step(stmtSelectProject) == SQLITE_ROW) {
            const unsigned char* nameText = sqlite3_column_text(stmtSelectProject, 0);
            if (nameText) sourceName = reinterpret_cast<const char*>(nameText);

            metersPerPixel = sqlite3_column_double(stmtSelectProject, 1);
            mapWidthPx     = sqlite3_column_int(stmtSelectProject, 2);
            mapHeightPx    = sqlite3_column_int(stmtSelectProject, 3);
            scaleMeters    = sqlite3_column_int(stmtSelectProject, 4);
            scalePixels    = sqlite3_column_int(stmtSelectProject, 5);
        } else {
            sqlite3_finalize(stmtSelectProject);
            exec_sql("ROLLBACK;");
            return -1;
        }
        sqlite3_finalize(stmtSelectProject);

        // 2) Créer le nouveau projet
        std::string duplicatedName = sourceName + " (copie)";

        const char* sqlInsertProject =
            "INSERT INTO projects(name, meters_per_pixel, base_width_px, base_height_px, scale_meters, scale_pixels) "
            "VALUES (?, ?, ?, ?, ?, ?);";

        sqlite3_stmt* stmtInsertProject = nullptr;
        if (sqlite3_prepare_v2(db, sqlInsertProject, -1, &stmtInsertProject, nullptr) != SQLITE_OK) {
            exec_sql("ROLLBACK;");
            return -1;
        }

        sqlite3_bind_text(stmtInsertProject, 1, duplicatedName.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_double(stmtInsertProject, 2, metersPerPixel);
        sqlite3_bind_int(stmtInsertProject, 3, mapWidthPx);
        sqlite3_bind_int(stmtInsertProject, 4, mapHeightPx);
        sqlite3_bind_int(stmtInsertProject, 5, scaleMeters);
        sqlite3_bind_int(stmtInsertProject, 6, scalePixels);

        if (sqlite3_step(stmtInsertProject) != SQLITE_DONE) {
            sqlite3_finalize(stmtInsertProject);
            exec_sql("ROLLBACK;");
            return -1;
        }

        int newProjectId = static_cast<int>(sqlite3_last_insert_rowid(db));
        sqlite3_finalize(stmtInsertProject);

        // 3) Ajouter uniquement le demandeur comme owner
        const char* sqlInsertOwner =
            "INSERT INTO project_members(project_id, user_id, role) VALUES (?, ?, 'owner');";

        sqlite3_stmt* stmtInsertOwner = nullptr;
        if (sqlite3_prepare_v2(db, sqlInsertOwner, -1, &stmtInsertOwner, nullptr) != SQLITE_OK) {
            exec_sql("ROLLBACK;");
            return -1;
        }

        sqlite3_bind_int(stmtInsertOwner, 1, newProjectId);
        sqlite3_bind_int(stmtInsertOwner, 2, newOwnerUserId);

        if (sqlite3_step(stmtInsertOwner) != SQLITE_DONE) {
            sqlite3_finalize(stmtInsertOwner);
            exec_sql("ROLLBACK;");
            return -1;
        }
        sqlite3_finalize(stmtInsertOwner);

        // 4) Copier l'historique/events
        const char* sqlCopyEvents =
            "INSERT INTO events(project_id, layer_id, event_type, payload, server_seq, timestamp) "
            "SELECT ?, layer_id, event_type, payload, server_seq, timestamp "
            "FROM events WHERE project_id = ? "
            "ORDER BY server_seq ASC;";

        sqlite3_stmt* stmtCopyEvents = nullptr;
        if (sqlite3_prepare_v2(db, sqlCopyEvents, -1, &stmtCopyEvents, nullptr) != SQLITE_OK) {
            exec_sql("ROLLBACK;");
            return -1;
        }

        std::string newProjectIdStr = std::to_string(newProjectId);
        std::string sourceProjectIdStr = std::to_string(sourceProjectId);

        sqlite3_bind_text(stmtCopyEvents, 1, newProjectIdStr.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmtCopyEvents, 2, sourceProjectIdStr.c_str(), -1, SQLITE_TRANSIENT);

        if (sqlite3_step(stmtCopyEvents) != SQLITE_DONE) {
            sqlite3_finalize(stmtCopyEvents);
            exec_sql("ROLLBACK;");
            return -1;
        }
        sqlite3_finalize(stmtCopyEvents);

        exec_sql("COMMIT;");
        return newProjectId;
    }

        
    

    std::vector<ProjectMetaData> get_project_list() {
        std::lock_guard<std::mutex> lock(db_mutex);
        std::vector<ProjectMetaData> projectList;
        const char* sql = "SELECT id, name, meters_per_pixel, base_width_px, base_height_px, scale_meters, scale_pixels FROM projects;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return projectList;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            ProjectMetaData project;
            project.id = sqlite3_column_int(stmt, 0);
            const unsigned char* nameText = sqlite3_column_text(stmt, 1);
            if (nameText) project.name = reinterpret_cast<const char*>(nameText);
            project.metersPerPixel = sqlite3_column_double(stmt, 2);
            project.mapWidthPx = sqlite3_column_int(stmt, 3);
            project.mapHeightPx = sqlite3_column_int(stmt, 4);
            project.scaleMeters = sqlite3_column_int(stmt, 5);
            project.scalePixels = sqlite3_column_int(stmt, 6);
            projectList.push_back(project);
        }
        sqlite3_finalize(stmt);
        return projectList;
    }

    bool delete_project(int id) {
        std::lock_guard<std::mutex> lock(db_mutex);
        const char* sql = "DELETE FROM projects WHERE id = ?;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;
        sqlite3_bind_int(stmt, 1, id);
        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return (rc == SQLITE_DONE);
    }

    bool rename_project(int id, const std::string& new_name) {
        std::lock_guard<std::mutex> lock(db_mutex);
        const char* sql = "UPDATE projects SET name = ? WHERE id = ?;";
        sqlite3_stmt* stmt = nullptr;

        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;

        sqlite3_bind_text(stmt, 1, new_name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 2, id);

        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        
        return (rc == SQLITE_DONE);
    }

    std::string get_user_role_in_project(int projectId, int userId) {
        std::lock_guard<std::mutex> lock(db_mutex);
        if (!db) return "";

        const char* sql =
            "SELECT role FROM project_members WHERE project_id = ? AND user_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return "";

        sqlite3_bind_int(stmt, 1, projectId);
        sqlite3_bind_int(stmt, 2, userId);

        std::string role;
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            const unsigned char* txt = sqlite3_column_text(stmt, 0);
            if (txt) role = reinterpret_cast<const char*>(txt);
        }

        sqlite3_finalize(stmt);
        return role;
    }

    ProjectMetaData get_project_metadata(int projectId) {
        std::lock_guard<std::mutex> lock(db_mutex);
        ProjectMetaData project;
        if (!db) return project;

        const char* sql =
            "SELECT id, name, meters_per_pixel, base_width_px, base_height_px, scale_meters, scale_pixels FROM projects WHERE id = ?;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return project;

        sqlite3_bind_int(stmt, 1, projectId);

        if (sqlite3_step(stmt) == SQLITE_ROW) {
            project.id = sqlite3_column_int(stmt, 0);
            const unsigned char* nameText = sqlite3_column_text(stmt, 1);
            if (nameText) project.name = reinterpret_cast<const char*>(nameText);
            project.metersPerPixel = sqlite3_column_double(stmt, 2);
            if (!std::isfinite(project.metersPerPixel) || project.metersPerPixel <= 0.0) {
                project.metersPerPixel = 1.0;
            }
            project.mapWidthPx = std::max(1, sqlite3_column_int(stmt, 3));
            project.mapHeightPx = std::max(1, sqlite3_column_int(stmt, 4));
            project.scaleMeters = std::max(1, sqlite3_column_int(stmt, 5));
            project.scalePixels = std::max(1, sqlite3_column_int(stmt, 6));
        }

        sqlite3_finalize(stmt);
        return project;
    }

    bool user_has_access_to_project(int projectId, int userId) {
        return !get_user_role_in_project(projectId, userId).empty();
    }

    bool verif_role(int userId,int projectId,const std::string& new_role){
        std::lock_guard<std::mutex> lock(db_mutex);
        std::cout <<" user ID:" << userId<<std::endl;
        std::cout <<" projet ID:" << projectId<<std::endl;
        std::cout <<" new_role :" << new_role<<std::endl;

        if (!db) return false;

        const char* sql = "SELECT role FROM project_members WHERE project_id = ? AND user_id = ?;";
        sqlite3_stmt* stmt = nullptr;

        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            std::cerr << "[DB] Prepare failed: " << sqlite3_errmsg(db) << "\n";
            return false;
        }

        sqlite3_bind_int(stmt, 1, projectId);
        sqlite3_bind_int(stmt, 2, userId);

        bool result = false;
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            // Read the role string from the database
            const unsigned char* roleText = sqlite3_column_text(stmt, 0);
            if (roleText) {
                std::string role = reinterpret_cast<const char*>(roleText);

                if (role == "owner" || role == "editor" || new_role == "viewer") {
                    result = true; 
                } 
                else{
                    result = false;
                }
            }
        }
    sqlite3_finalize(stmt);
    return result;
    }

    std::string generate_code(){
        const std::string charset = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
        boost::random::random_device rng;
        boost::random::uniform_int_distribution<> dist(0,charset.size() -1);
        std::string result;
        result.reserve(8);
        for (int i = 0;i< 8;i++){
            result += charset[dist(rng)];
        }
        return result;
    }

    std::string add_code(int projectId,const std::string& new_role){
        std::lock_guard<std::mutex> lock(db_mutex);
        int rc;
        if (!db) return "";
        const char* sql = "INSERT INTO share_code(code,project_id,role) VALUES (?,?,?);";
        sqlite3_stmt* stmt = nullptr;

        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
                std::cerr << "[DB] Prepare failed: " << sqlite3_errmsg(db) << "\n";
                return "";
        }
        // Loop to guarantee unique code
        std::string code;
        while (true){
            code = generate_code();
            
            sqlite3_bind_text(stmt, 1, code.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int(stmt,2,projectId);
            sqlite3_bind_text(stmt,3,new_role.c_str(),-1,SQLITE_TRANSIENT);

            rc = sqlite3_step(stmt);
            if (rc == SQLITE_DONE){ // Successful insertion
                break;
            }
            else if (rc == SQLITE_CONSTRAINT){ //UNIQUEness violated
                sqlite3_clear_bindings(stmt);
                sqlite3_reset(stmt);
            }
            else{ // DB error
                break;
            }
        }
        sqlite3_finalize(stmt);
        if (rc == SQLITE_DONE){
            return (code);
        }
        return("Error during generation");
    }

    int check_used_code(const std::string& code){
        std::lock_guard<std::mutex> lock(db_mutex);
        if (!db) return -1;
        const char* sql = "SELECT used,project_id FROM share_code WHERE code = ?;";

        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
                std::cerr << "[DB] Prepare failed: " << sqlite3_errmsg(db) << "\n";
                return -1;
        }

        sqlite3_bind_text(stmt, 1, code.c_str(), -1, SQLITE_TRANSIENT);
        int used = true;
        int projectId= -1;
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            used = sqlite3_column_int(stmt, 0);
            if (!used){
                projectId = sqlite3_column_int(stmt,1);
            }
        }

        sqlite3_finalize(stmt);
        return projectId;
    }

    bool valid_user(int userId,int projectId){
        std::lock_guard<std::mutex> lock(db_mutex);
        if (!db) return true;
        const char* sql = "SELECT user_id FROM project_members WHERE project_id = ?;";

        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
                std::cerr << "[DB] Prepare failed: " << sqlite3_errmsg(db) << "\n";
                return false;
        }

        sqlite3_bind_int(stmt,1,projectId);
        bool valid = false;
        while (sqlite3_step(stmt) == SQLITE_ROW){
            if (userId == sqlite3_column_int(stmt,0)){
                valid = true;
                continue;
            }
        }
        sqlite3_finalize(stmt);
        return valid;
    }

    bool add_project_member(int userId,const std::string& code){ //with code get role and projectId, then add userId,projId,and role to project_members table
        std::lock_guard<std::mutex> lock(db_mutex);
        const unsigned char* role;
        int projectId = -1;

        if (!db) return true;
        exec_sql("BEGIN TRANSACTION;");

        //
        //  Get the role and projectId associated with the inputted code
        //
        const char* sql1 = "SELECT role,project_id FROM share_code WHERE code = ?;";
        
        sqlite3_stmt* stmt1 = nullptr;
        if (sqlite3_prepare_v2(db, sql1, -1, &stmt1, nullptr) != SQLITE_OK){
            std::cerr << "[DB] Prepare failed: " << sqlite3_errmsg(db) << "\n";
            exec_sql("ROLLBACK;");
            return false;
        }

        sqlite3_bind_text(stmt1, 1, code.c_str(), -1, SQLITE_TRANSIENT);

        if (sqlite3_step(stmt1) != SQLITE_ROW){
            sqlite3_finalize(stmt1);
            exec_sql("ROLLBACK;");
        }

        role = sqlite3_column_text(stmt1,0);
        projectId = sqlite3_column_int(stmt1,1);
        std::string role_str = std::string(reinterpret_cast<const char*>(role));
        sqlite3_finalize(stmt1);

        //
        //  Add the user to the project using collected informations
        //
        
        const char* sql2 = "INSERT INTO project_members(project_id,user_id,role) VALUES(?,?,?);";

        sqlite3_stmt* stmt2 = nullptr;
        if (sqlite3_prepare_v2(db, sql2, -1, &stmt2, nullptr) != SQLITE_OK){
            std::cerr << "[DB] Prepare failed: " << sqlite3_errmsg(db) << "\n";
            exec_sql("ROLLBACK;");
            return false;
        }

        sqlite3_bind_int(stmt2, 1, projectId);
        sqlite3_bind_int(stmt2, 2, userId);
        sqlite3_bind_text(stmt2, 3, role_str.c_str(), -1, SQLITE_TRANSIENT);

        if (sqlite3_step(stmt2) != SQLITE_DONE){
            sqlite3_finalize(stmt2);
            exec_sql("ROLLBACK;");
            return false;
        }

        sqlite3_finalize(stmt2);

        //
        //  update code state to used in the table
        //

        const char* sql3 = "UPDATE share_code SET used = ? WHERE code = ?;";

        sqlite3_stmt* stmt3 = nullptr;
        if (sqlite3_prepare_v2(db, sql3, -1, &stmt3, nullptr) != SQLITE_OK){
            std::cerr << "[DB] Prepare failed: " << sqlite3_errmsg(db) << "\n";
            exec_sql("ROLLBACK;");
            return false;
        }
        int used = 1;
        sqlite3_bind_int(stmt3,1,used);
        sqlite3_bind_text(stmt3, 2, code.c_str(), -1, SQLITE_TRANSIENT);
        
        
        if (sqlite3_step(stmt3) != SQLITE_DONE){
            sqlite3_finalize(stmt3);
            exec_sql("ROLLBACK;");
            return false;
        }
        sqlite3_finalize(stmt3);

        //  commit the 3 sql transactions
        exec_sql("COMMIT;");
        return true;
    }

    std::vector<ProjectMetaData> get_project_list_for_user(int userId) {
        std::lock_guard<std::mutex> lock(db_mutex);
        std::vector<ProjectMetaData> projectList;
        if (!db) return projectList;

        const char* sql =
            "SELECT p.id, p.name, pm.role, p.meters_per_pixel, p.base_width_px, p.base_height_px, p.scale_meters, p.scale_pixels "
            "FROM projects p "
            "JOIN project_members pm ON pm.project_id = p.id "
            "WHERE pm.user_id = ? "
            "ORDER BY p.id ASC;";

        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return projectList;

        sqlite3_bind_int(stmt, 1, userId);

        while (sqlite3_step(stmt) == SQLITE_ROW) {
            ProjectMetaData project;
            project.id = sqlite3_column_int(stmt, 0);

            const unsigned char* nameText = sqlite3_column_text(stmt, 1);
            if (nameText) project.name = reinterpret_cast<const char*>(nameText);

            const unsigned char* roleText = sqlite3_column_text(stmt, 2);
            if (roleText) project.role = reinterpret_cast<const char*>(roleText);

            project.metersPerPixel = sqlite3_column_double(stmt, 3);
            project.mapWidthPx = sqlite3_column_int(stmt, 4);
            project.mapHeightPx = sqlite3_column_int(stmt, 5);
            project.scaleMeters = sqlite3_column_int(stmt, 6);
            project.scalePixels = sqlite3_column_int(stmt, 7);
            projectList.push_back(project);
        }

        sqlite3_finalize(stmt);
        return projectList;
    }

    std::vector<ProjectMemberInfo> get_project_members(int projectId) {
        std::lock_guard<std::mutex> lock(db_mutex);
        std::vector<ProjectMemberInfo> members;
        if (!db) return members;

        const char* sql =
            "SELECT u.id, u.username, pm.role "
            "FROM project_members pm "
            "JOIN users u ON u.id = pm.user_id "
            "WHERE pm.project_id = ? "
            "ORDER BY "
            "CASE pm.role "
            " WHEN 'owner' THEN 0 "
            " WHEN 'editor' THEN 1 "
            " WHEN 'viewer' THEN 2 "
            " ELSE 3 END, "
            "u.username COLLATE NOCASE ASC;";

        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return members;

        sqlite3_bind_int(stmt, 1, projectId);

        while (sqlite3_step(stmt) == SQLITE_ROW) {
            ProjectMemberInfo m;
            m.userId = sqlite3_column_int(stmt, 0);

            const unsigned char* userText = sqlite3_column_text(stmt, 1);
            if (userText) m.username = reinterpret_cast<const char*>(userText);

            const unsigned char* roleText = sqlite3_column_text(stmt, 2);
            if (roleText) m.role = reinterpret_cast<const char*>(roleText);

            members.push_back(m);
        }

        sqlite3_finalize(stmt);
        return members;
    }

    bool update_project_member_role(int projectId, int targetUserId, const std::string& newRole) {
        std::lock_guard<std::mutex> lock(db_mutex);
        if (!db || !is_valid_project_role(newRole)) return false;

        const char* sql =
            "UPDATE project_members SET role = ? "
            "WHERE project_id = ? AND user_id = ?;";

        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;

        sqlite3_bind_text(stmt, 1, newRole.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 2, projectId);
        sqlite3_bind_int(stmt, 3, targetUserId);

        int rc = sqlite3_step(stmt);
        bool ok = (rc == SQLITE_DONE && sqlite3_changes(db) > 0);
        sqlite3_finalize(stmt);
        return ok;
    }

    bool remove_project_member(int projectId, int targetUserId) {
        std::lock_guard<std::mutex> lock(db_mutex);
        if (!db) return false;

        const char* sql =
            "DELETE FROM project_members WHERE project_id = ? AND user_id = ?;";

        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;

        sqlite3_bind_int(stmt, 1, projectId);
        sqlite3_bind_int(stmt, 2, targetUserId);

        int rc = sqlite3_step(stmt);
        bool ok = (rc == SQLITE_DONE && sqlite3_changes(db) > 0);
        sqlite3_finalize(stmt);
        return ok;
    }

    int count_project_owners(int projectId) {
        std::lock_guard<std::mutex> lock(db_mutex);
        if (!db) return 0;

        const char* sql =
            "SELECT COUNT(*) FROM project_members "
            "WHERE project_id = ? AND role = 'owner';";

        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return 0;

        sqlite3_bind_int(stmt, 1, projectId);

        int count = 0;
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            count = sqlite3_column_int(stmt, 0);
        }

        sqlite3_finalize(stmt);
        return count;
    }

    bool transfer_project_ownership(int projectId, int oldOwnerUserId, int newOwnerUserId) {
        std::lock_guard<std::mutex> lock(db_mutex);
        if (!db) return false;

        exec_sql("BEGIN TRANSACTION;");

        const char* sql1 =
            "UPDATE project_members SET role = 'editor' "
            "WHERE project_id = ? AND user_id = ? AND role = 'owner';";

        sqlite3_stmt* stmt1 = nullptr;
        if (sqlite3_prepare_v2(db, sql1, -1, &stmt1, nullptr) != SQLITE_OK) {
            exec_sql("ROLLBACK;");
            return false;
        }

        sqlite3_bind_int(stmt1, 1, projectId);
        sqlite3_bind_int(stmt1, 2, oldOwnerUserId);

        if (sqlite3_step(stmt1) != SQLITE_DONE || sqlite3_changes(db) == 0) {
            sqlite3_finalize(stmt1);
            exec_sql("ROLLBACK;");
            return false;
        }
        sqlite3_finalize(stmt1);

        const char* sql2 =
            "UPDATE project_members SET role = 'owner' "
            "WHERE project_id = ? AND user_id = ?;";

        sqlite3_stmt* stmt2 = nullptr;
        if (sqlite3_prepare_v2(db, sql2, -1, &stmt2, nullptr) != SQLITE_OK) {
            exec_sql("ROLLBACK;");
            return false;
        }

        sqlite3_bind_int(stmt2, 1, projectId);
        sqlite3_bind_int(stmt2, 2, newOwnerUserId);

        if (sqlite3_step(stmt2) != SQLITE_DONE || sqlite3_changes(db) == 0) {
            sqlite3_finalize(stmt2);
            exec_sql("ROLLBACK;");
            return false;
        }
        sqlite3_finalize(stmt2);

        exec_sql("COMMIT;");
        return true;
    }

    // Chat message methods

    bool add_message(int userId, int projectId, const std::string& textmessage, const std::string& time){
        std::lock_guard<std::mutex> lock(db_mutex);
        const char* sql = "INSERT INTO chat_message(user_id, project_id, message, time) VALUES (?, ?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;

        if (sqlite3_prepare_v2(db,sql,-1,&stmt,nullptr) != SQLITE_OK) return false;
        
        sqlite3_bind_int(stmt,1,userId);
        sqlite3_bind_int(stmt,2,projectId);
        sqlite3_bind_text(stmt,3,textmessage.c_str(),-1,SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt,4,time.c_str(),-1,SQLITE_TRANSIENT);
        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return (rc == SQLITE_DONE);
    }

    std::vector<ChatMessage> show_messages(int projectId){
        std::lock_guard<std::mutex> lock(db_mutex);
        std::vector<ChatMessage> chatMessage;
        if (!db) return chatMessage;

        const char* sql = "SELECT user_id, message, time FROM chat_message WHERE project_id = ?;";

        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return chatMessage;

        sqlite3_bind_int(stmt, 1, projectId);

        while (sqlite3_step(stmt) == SQLITE_ROW) {
            ChatMessage message;
            message.userId = sqlite3_column_int(stmt,0);

            const unsigned char* textContent = sqlite3_column_text(stmt,1);
            if(textContent) message.content = reinterpret_cast<const char*>(textContent);

            const unsigned char* textTime = sqlite3_column_text(stmt,2);
            if(textContent) message.time = reinterpret_cast<const char*>(textTime);

            chatMessage.push_back(message);
        }
        sqlite3_finalize(stmt);
        return chatMessage;
    }

};


// Global database instance
static std::unique_ptr<DatabaseManager> g_db;

// ============================================================================
// SESSION & ROOM MANAGEMENT
// ============================================================================

struct Session : std::enable_shared_from_this<Session> {
    ConnId id{};
    std::string currentProjectId;
    std::mutex writeMutex;
    ws::stream<tcp::socket> wss;

    bool isAuthenticated = false;
    int  userId   = -1;
    std::string username;

    explicit Session(tcp::socket&& socket) : wss(std::move(socket)) {}
};

// Broadcast un message a une seule session actuelle du client (different de send_to_user)
static void send_to_session(const std::shared_ptr<Session>& s, const std::string& msg) {
    if (!s) return;
    std::lock_guard<std::mutex> lk(s->writeMutex);
    beast::error_code ec;
    s->wss.text(true);
    s->wss.write(asio::buffer(msg), ec);
}

static std::unordered_map<std::string, std::unordered_set<ConnId>> g_rooms;
static std::unordered_map<ConnId, std::shared_ptr<Session>>        g_sessions;
static std::mutex g_stateMutex;

/* Broadcast un message aux clients connectés dans un room (projet en mode dessin) */
static void broadcast_to_room(const std::string& projectId, const std::string& msg, ConnId exceptId = 0) {
    std::vector<std::shared_ptr<Session>> targets;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        auto it = g_rooms.find(projectId);
        if (it == g_rooms.end()) return;
        for (ConnId cid : it->second) {
            if (cid == exceptId) continue;
            auto sit = g_sessions.find(cid);
            if (sit != g_sessions.end()) targets.push_back(sit->second);
        }
    }
    for (auto& s : targets) send_to_session(s, msg);
}

/* Broadcast la modification de la liste des projets aux clients connectés sur l'application */                                           //pas utilisee
static void broadcast_to_all(const std::string& msg, ConnId exceptId = 0) {
    std::vector<std::shared_ptr<Session>> targets;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);

        for (const auto& [cid, session] : g_sessions) {
            if (cid == exceptId) continue;
            if (session) targets.push_back(session);
        }
    }

    for (auto& s : targets) {
        send_to_session(s, msg);
    }
}

/* Broadcast un message aux membres d'un meme projet */
static void broadcast_to_project_members(int projectId, const std::string& msg, ConnId exceptId = 0){
    std::vector<std::shared_ptr<Session>> targets; 
    std::lock_guard<std::mutex> lk(g_stateMutex);

    for (const auto& [cid, sess] : g_sessions) {
        if (!sess) continue;
        if (cid == exceptId) continue;
        if (sess->userId <= 0) continue;

        if (g_db->user_has_access_to_project(projectId, sess->userId)) {
            targets.push_back(sess);
        }
    }

    for (auto& s : targets) {
        send_to_session(s, msg);
    }

}

// Envoie un message au client connecté ayant le userId spécifié (utile lors de la suppression de cet utilisateur d'un projet)
// si cet user ouvre une 2e session avec le meme userId, il sera notifier
static void send_to_user(int userId, const std::string& msg, ConnId exceptId = 0){
    std::vector<std::shared_ptr<Session>> targets;

    {
        std::lock_guard<std::mutex> lk(g_stateMutex);

        for (const auto& [cid, sess] : g_sessions) {
            if (!sess) continue;
            if (cid == exceptId) continue;
            if (sess->userId != userId) continue;

            targets.push_back(sess);
        }
    }

    for (auto& s : targets) {
        send_to_session(s, msg);
    }
}

static void leave_current_room_locked(const std::shared_ptr<Session>& session) {
    if (!session || session->currentProjectId.empty()) return;
    auto it = g_rooms.find(session->currentProjectId);
    if (it != g_rooms.end()) {
        it->second.erase(session->id);
        if (it->second.empty()) g_rooms.erase(it);
    }
    session->currentProjectId.clear();
}

// Retire immédiatement toutes les sessions d'un projet supprimé afin qu'aucun
// client ne reste attaché à une room devenue invalide.
static void evict_project_room_locked(const std::string& projectId) {
    auto it = g_rooms.find(projectId);
    if (it == g_rooms.end()) return;

    for (ConnId cid : it->second) {
        auto sit = g_sessions.find(cid);
        if (sit != g_sessions.end() && sit->second && sit->second->currentProjectId == projectId) {
            sit->second->currentProjectId.clear();
        }
    }

    g_rooms.erase(it);
}

// ============================================================================
// PROJECT STATE
// ============================================================================

struct ProjectState {
    std::mutex    mtx;
    std::uint64_t serverSeq = 0;
};

static std::unordered_map<std::string, std::shared_ptr<ProjectState>> g_projects;
static std::mutex g_projectsMutex;

static std::shared_ptr<ProjectState> get_project_state(const std::string& projectId) {
    std::lock_guard<std::mutex> lk(g_projectsMutex);
    auto it = g_projects.find(projectId);
    if (it != g_projects.end()) return it->second;
    auto ps = std::make_shared<ProjectState>();
    ps->serverSeq = g_db->get_max_server_seq(projectId);
    g_projects[projectId] = ps;
    std::cout << "Restored project " << projectId << " with serverSeq=" << ps->serverSeq << "\n";
    return ps;
}

static std::string payload_string_value(const json& payload, const char* key) {
    if (!payload.is_object() || !payload.contains(key)) return {};
    const json& value = payload.at(key);
    if (value.is_string()) return value.get<std::string>();
    if (value.is_number_integer()) return std::to_string(value.get<long long>());
    if (value.is_number_unsigned()) return std::to_string(value.get<unsigned long long>());
    return {};
}

static std::string infer_layer_id_from_payload(const json& payload) {
    return payload_string_value(payload, "layerId");
}

static std::string broadcast_type_for_event(const std::string& eventType) {
    if (eventType == "layer.create") return "evt.layer.created";
    if (eventType == "layer.delete") return "evt.layer.deleted";
    if (eventType == "layer.priority") return "evt.layer.priority";
    if (eventType == "layer.offset") return "evt.layer.offset";
    if (eventType == "layer.visibility") return "evt.layer.visibility";
    if (eventType == "layer.bitmap.replace") return "evt.layer.bitmap.replaced";
    if (eventType == "pixel.brush.stroke") return "evt.pixel.stroke.applied";
    if (eventType == "object.sprite.place") return "evt.object.sprite.placed";
    if (eventType == "object.selection.move") return "evt.object.selection.moved";
    if (eventType == "object.selection.delete") return "evt.object.selection.deleted";
    return {};
}

static json build_broadcast_payload_for_event(const std::string& projectId,
                                              const std::string& eventType,
                                              const json& payload,
                                              std::uint64_t seq,
                                              const std::shared_ptr<Session>& session) {
    const std::string layerId = infer_layer_id_from_payload(payload);

    if (eventType == "layer.create") {
        return json{{"projectId", projectId},
                    {"layerId", layerId},
                    {"name", payload.contains("name") ? payload.at("name") : json("")},
                    {"layerType", payload.contains("layerType") ? payload.at("layerType") : json("pixel")},
                    {"userId", session->userId},
                    {"username", session->username},
                    {"serverSeq", seq}};
    }
    if (eventType == "layer.delete") {
        return json{{"projectId", projectId},
                    {"layerId", layerId},
                    {"userId", session->userId},
                    {"username", session->username},
                    {"serverSeq", seq}};
    }
    if (eventType == "layer.priority") {
        return json{{"projectId", projectId},
                    {"layerId", layerId},
                    {"newIndex", payload.value("newIndex", -1)},
                    {"userId", session->userId},
                    {"username", session->username},
                    {"serverSeq", seq}};
    }
    if (eventType == "layer.offset") {
        return json{{"projectId", projectId},
                    {"layerId", layerId},
                    {"dx", payload.value("dx", 0)},
                    {"dy", payload.value("dy", 0)},
                    {"userId", session->userId},
                    {"username", session->username},
                    {"serverSeq", seq}};
    }
    if (eventType == "layer.visibility") {
        return json{{"projectId", projectId},
                    {"layerId", layerId},
                    {"visible", payload.value("visible", true)},
                    {"userId", session->userId},
                    {"username", session->username},
                    {"serverSeq", seq}};
    }
    if (eventType == "layer.bitmap.replace") {
        return json{{"projectId", projectId},
                    {"serverSeq", seq},
                    {"userId", session->userId},
                    {"username", session->username},
                    {"bitmap", payload}};
    }
    if (eventType == "pixel.brush.stroke") {
        return json{{"projectId", projectId},
                    {"serverSeq", seq},
                    {"fromConnId", session->id},
                    {"userId", session->userId},
                    {"stroke", payload}};
    }
    if (eventType == "object.sprite.place") {
        return json{{"projectId", projectId},
                    {"serverSeq", seq},
                    {"fromConnId", session->id},
                    {"userId", session->userId},
                    {"sprite", payload}};
    }
    if (eventType == "object.selection.move") {
        return json{{"projectId", projectId},
                    {"serverSeq", seq},
                    {"fromConnId", session->id},
                    {"userId", session->userId},
                    {"move", payload}};
    }
    if (eventType == "object.selection.delete") {
        return json{{"projectId", projectId},
                    {"serverSeq", seq},
                    {"fromConnId", session->id},
                    {"userId", session->userId},
                    {"deletion", payload}};
    }

    return payload;
}

static bool save_and_broadcast_event(const std::string& projectId,
                                     const std::string& eventType,
                                     const json& payload,
                                     const std::shared_ptr<Session>& session,
                                     ConnId exceptId,
                                     std::uint64_t* outSeq = nullptr) {
    if (projectId.empty() || !session) {
        return false;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    const std::string timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    g_db->save_event(projectId,
                     infer_layer_id_from_payload(payload),
                     eventType,
                     payload.dump(),
                     seq,
                     timestamp);

    const std::string broadcastType = broadcast_type_for_event(eventType);
    if (!broadcastType.empty()) {
        broadcast_to_room(projectId,
                          make_message(broadcastType.c_str(),
                                       build_broadcast_payload_for_event(projectId, eventType, payload, seq, session)),
                          exceptId);
    }

    if (outSeq) {
        *outSeq = seq;
    }
    return true;
}

static std::string make_undo_txn_id(ConnId connId) {
    const auto micros = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    return "undo-" + std::to_string(connId) + "-" + std::to_string(micros);
}






//permission check Viewer

static bool can_edit_project_content(std::shared_ptr<Session> session, int projectId, const json& reqId)
{
    std::string role = g_db->get_user_role_in_project(projectId, session->userId);

    if (role == "owner" || role == "editor") {
        return true;
    }

    send_to_session(session, make_message(
        "err.operation_failed",
        json{
            {"code", "ERR_UNAUTHORIZED"},
            {"message", "Vous n'avez pas le droit de modifier ce projet"}
        },
        reqId
    ));
    return false;
}



// ============================================================================
// SESSION THREAD
// ============================================================================

static void session_thread(std::shared_ptr<Session> session) {
    try {
        session->wss.set_option(ws::stream_base::timeout::suggested(beast::role_type::server));
        session->wss.accept();
        std::cout << "WebSocket handshake OK (connId=" << session->id << ")\n";

        for (;;) {
            beast::flat_buffer buffer;
            beast::error_code  ec;

            session->wss.read(buffer, ec);
            if (ec == ws::error::closed) {
                std::cout << "Client closed cleanly (connId=" << session->id << ")\n";
                break;
            }
            if (ec) {
                std::cout << "Read error (connId=" << session->id << "): " << ec.message() << "\n";
                break;
            }

            std::string raw = beast::buffers_to_string(buffer.data());
            std::cout << "RECV (connId=" << session->id << "): " << raw << "\n";

            json reqId = nullptr;
            try {
                json in = json::parse(raw);
                reqId = in.contains("requestId") ? in["requestId"] : nullptr;

                if (!in.contains("type") || !in["type"].is_string()) {
                    send_to_session(session, make_message("err.invalid_payload",
                        json{ {"code","ERR_INVALID_PAYLOAD"}, {"message","Missing/invalid type"} },
                        reqId));
                    continue;
                }

                std::string type    = in["type"].get<std::string>();
                json        payload = in.value("payload", json::object());

                // ----------------------------------------------------------------
                // SIGNUP
                // ----------------------------------------------------------------
                if (type == "req.auth.signup") {
                    std::string user = payload.value("username", "");
                    std::string pass = payload.value("password", "");

                    if (!validate_username(user)) {
                        send_to_session(session, make_message("err.auth",
                            json{ {"code","ERR_INVALID_USERNAME"},
                                  {"message","Le pseudonyme doit faire entre 3 et 15 caracteres (lettres, chiffres, _)"} },
                            reqId));
                        continue;
                    }
                    if (!validate_password(pass)) {
                        send_to_session(session, make_message("err.auth",
                            json{ {"code","ERR_INVALID_PASSWORD"},
                                  {"message","Le mot de passe doit faire au moins 4 caracteres"} },
                            reqId));
                        continue;
                    }

                    int userId = g_db->signup_user(user, pass);
                    if (userId > 0) {
                        send_to_session(session, make_message("res.auth.signup_ok",
                            json{ {"userId", userId} }, reqId));
                    } else if (userId == -2) {
                        send_to_session(session, make_message("err.auth",
                            json{ {"code","ERR_USERNAME_EXISTS"},
                                  {"message","Ce pseudonyme est deja pris"} }, reqId));
                    } else {
                        send_to_session(session, make_message("err.auth",
                            json{ {"code","ERR_SERVER_ERROR"},
                                  {"message","Erreur interne lors de l'inscription"} }, reqId));
                    }
                    continue;
                }

                // ----------------------------------------------------------------
                // LOGIN
                // ----------------------------------------------------------------
                if (type == "req.auth.login") {
                    std::string user = payload.value("username", "");
                    std::string pass = payload.value("password", "");

                    if (!validate_username(user) || !validate_password(pass)) {
                        send_to_session(session, make_message("err.auth",
                            json{ {"code","ERR_AUTH_FAILED"},
                                  {"message","Identifiants invalides"} }, reqId));
                        continue;
                    }

                    int userId = g_db->login_user(user, pass);
                    if (userId > 0) {
                        session->isAuthenticated = true;
                        session->userId          = userId;
                        session->username        = user;
                        send_to_session(session, make_message("res.auth.login_ok",
                            json{ {"userId", userId} }, reqId));
                    } else {
                        send_to_session(session, make_message("err.auth",
                            json{ {"code","ERR_AUTH_FAILED"},
                                  {"message","Identifiants invalides"} }, reqId));
                    }
                    continue;
                }

                // ----------------------------------------------------------------
                // VERIFICATION AUTH — toutes les operations suivantes l'exigent
                // ----------------------------------------------------------------
                if (!session->isAuthenticated) {
                    send_to_session(session, make_message("err.operation_failed",
                        json{ {"code","ERR_UNAUTHORIZED"},
                              {"message","Authentification requise"} }, reqId));
                    continue;
                }

                // ----------------------------------------------------------------
                // CREATE PROJECT
                // ----------------------------------------------------------------
                if (type == "req.project.create") {
                    std::string name = payload.value("name", "");
                    int creatorId = session->userId;
                    int mapWidthPx = payload.value("mapWidthPx", 1500);
                    int mapHeightPx = payload.value("mapHeightPx", 1500);
                    int scaleMeters = payload.value("scaleMeters", 1);
                    int scalePixels = payload.value("scalePixels", 1);
                    double metersPerPixel = payload.value("metersPerPixel", 1.0);
                    if (name.empty() || name.size() > 100) {
                        send_to_session(session, make_message("err.project",
                            json{ {"message","Nom de projet invalide (1-100 caracteres)"} }, reqId));
                        continue;
                    }
                    if (mapWidthPx <= 0 || mapHeightPx <= 0) {
                        send_to_session(session, make_message("err.project",
                            json{ {"message","Dimensions invalides : largeur et hauteur doivent être strictement positives"} }, reqId));
                        continue;
                    }
                    if (scaleMeters <= 0 || scalePixels <= 0 || !std::isfinite(metersPerPixel) || metersPerPixel <= 0.0) {
                        send_to_session(session, make_message("err.project",
                            json{ {"message","Échelle invalide : les valeurs mètres/pixels doivent être strictement positives"} }, reqId));
                        continue;
                    }
                    int projectId = g_db->create_project(name, creatorId, mapWidthPx, mapHeightPx, scaleMeters, scalePixels, metersPerPixel);
                    if (projectId > 0) {
                        send_to_session(session, make_message("res.project.create_ok",
                            json{ {"projectId", projectId} }, reqId));
                    } else {
                        send_to_session(session, make_message("err.project",
                            json{ {"message","Erreur lors de la creation du projet"} }, reqId));
                    }
                    continue;
                }

                // ----------------------------------------------------------------
                // LIST PROJECTS
                // ----------------------------------------------------------------
                if (type == "req.project.list") {
                    auto projectList = g_db->get_project_list_for_user(session->userId);
                    send_to_session(session, make_message("res.project.list_ok", json{ {"projectList", projectList} }, reqId));
                    continue;
                }

                // ----------------------------------------------------------------
                // DELETE PROJECT
                // ----------------------------------------------------------------
                if (type == "req.project.delete") {
                    if (!payload.contains("projectId") || !payload["projectId"].is_number_integer()) {
                        send_to_session(session, make_message("err.invalid_payload",
                            json{ {"code","ERR_INVALID_PAYLOAD"},
                                  {"message","projectId manquant ou invalide"} }, reqId));
                        continue;
                    }

                    int projectId = payload["projectId"].get<int>();
                    if (projectId <= 0) {
                        send_to_session(session, make_message("err.invalid_payload", json{{"code","ERR_INVALID_PAYLOAD"},{"message","projectId manquant ou invalide"}}, reqId));
                        continue;
                    }

                    std::string role = g_db->get_user_role_in_project(projectId, session->userId);
                    if (role != "owner") {
                        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_UNAUTHORIZED"},{"message","Seul le propriétaire peut supprimer ce projet"}}, reqId));
                        continue;
                    }

                    bool ok = g_db->delete_project(projectId);
                    if (ok) {
                        const std::string projectIdStr = std::to_string(projectId);

                        {
                            std::lock_guard<std::mutex> lk(g_stateMutex);
                            evict_project_room_locked(projectIdStr);
                        }

                        {
                            std::lock_guard<std::mutex> lk(g_projectsMutex);
                            g_projects.erase(projectIdStr);
                        }

                        send_to_session(session, make_message("res.project.deleted",
                            json{ {"success_state", true} }, reqId));

                        // Après suppression, les permissions n'existent plus : on notifie donc
                        // tous les clients connectés pour qu'ils rechargent leur liste de projets.
                        broadcast_to_all(
                            make_message("evt.project.list.changed",
                                json{
                                    {"projectId", projectId},
                                    {"action", "deleted"}
                                })
                        );
                    } else {
                        send_to_session(session, make_message("err.project",
                            json{ {"message","Erreur lors de la suppression"} }, reqId));
                    }
                    continue;
                }

                // ----------------------------------------------------------------
                // RENAME PROJECT
                // ----------------------------------------------------------------
                if (type == "req.project.rename") {
                    std::string name = payload.value("name", "");
                    int projectId    = payload["projectId"].get<int>();

                    if (projectId <= 0 || name.empty() || name.size() > 100) {
                        send_to_session(session, make_message("err.invalid_payload",
                        json{{"code","ERR_INVALID_PAYLOAD"},{"message","projectId ou name invalide"}}, reqId));
                        continue;
                    }

                    std::string role = g_db->get_user_role_in_project(projectId, session->userId);
                    if (role != "owner" && role != "editor") {
                        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_UNAUTHORIZED"},{"message","Permissions insuffisantes"}}, reqId));
                        continue;
                    }

                    bool ok = g_db->rename_project(projectId, name);
                    if (ok) {
                        send_to_session(session, make_message("res.project.renamed",
                            json{ {"success_state", true} }, reqId));

                    broadcast_to_project_members(projectId, make_message("evt.project.list.changed", json{{"projectId", projectId}}),session->id);

                    } else {
                        send_to_session(session, make_message("err.project",
                            json{ {"message","Erreur lors du renommage"} }, reqId));
                    }
                    continue;
                }

                // ----------------------------------------------------------------
                // JOIN PROJECT
                // ----------------------------------------------------------------
                if (type == "req.project.join") {
                    if (!payload.contains("projectId") || !payload["projectId"].is_number_integer()) {
                        send_to_session(session, make_message("err.invalid_payload", json{ {"code","ERR_INVALID_PAYLOAD"}, {"message","payload.projectId manquant"} }, reqId));
                        continue;
                    }

                    int projectIdInt = payload["projectId"].get<int>();
                    std::string role = g_db->get_user_role_in_project(projectIdInt, session->userId);
                    if (role.empty()) {
                        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_UNAUTHORIZED"},{"message","Vous n'avez pas accès à ce projet"}}, reqId));
                        continue;
                    }

                    std::string projectId = std::to_string(projectIdInt);
                    const ProjectMetaData projectMeta = g_db->get_project_metadata(projectIdInt);

                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        leave_current_room_locked(session);
                        session->currentProjectId = projectId;
                        g_rooms[projectId].insert(session->id);
                    }

                    auto ps      = get_project_state(projectId);
                    auto history = g_db->load_events(projectId);

                    send_to_session(session, make_message("res.project.joined",
                        json{ {"projectId",  projectId},
                              {"role",       role},
                              {"mapWidthPx", projectMeta.mapWidthPx},
                              {"mapHeightPx", projectMeta.mapHeightPx},
                              {"scaleMeters", projectMeta.scaleMeters},
                              {"scalePixels", projectMeta.scalePixels},
                              {"metersPerPixel", projectMeta.metersPerPixel},
                              {"currentSeq", ps->serverSeq},
                              {"eventCount", history.size()},
                              {"history",    history} }, reqId));

                    broadcast_to_room(projectId, make_message("evt.presence.join",
                        json{ {"projectId", projectId},
                              {"connId",    session->id},
                              {"userId",    session->userId},
                              {"username",  session->username} }
                    ), session->id);

                    std::cout << "Client " << session->id
                              << " (user=" << session->username << ")"
                              << " joined project " << projectId
                              << " (seq=" << ps->serverSeq
                              << ", history=" << history.size() << " events)\n";
                    continue;
                }

                // ----------------------------------------------------------------
                // UPDATE PROJECT MEMBER LIST
                // ----------------------------------------------------------------
                if(type == "req.project.members.list") {
                    int projectId = payload.value("projectId", 0);
                    if (projectId <= 0) {
                        send_to_session(session, make_message("err.invalid_payload", json{{"code","ERR_INVALID_PAYLOAD"},{"message","projectId invalide"}}, reqId));
                        continue;
                    }

                    std::string role = g_db->get_user_role_in_project(projectId, session->userId);
                    if (role != "owner") {
                        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_UNAUTHORIZED"},{"message","Seul le propriétaire peut voir cette liste"}}, reqId));
                        continue;
                    }

                    auto members = g_db->get_project_members(projectId);

                    send_to_session(session, make_message("res.project.members.list_ok", json{ {"projectId", projectId}, {"membersList", members}}, reqId));
                    continue;
                }

                // ----------------------------------------------------------------
                // CHANGE PROJECT MEMBER ROLE
                // ----------------------------------------------------------------
                if (type == "req.project.member.update_role") {
                    int projectId     = payload.value("projectId", 0);
                    int targetUserId  = payload.value("targetUserId", 0);
                    std::string newRole = payload.value("newRole", "");

                    if (projectId <= 0 || targetUserId <= 0 || !is_valid_project_role(newRole)) {
                        send_to_session(session, make_message("err.invalid_payload", json{{"code","ERR_INVALID_PAYLOAD"},{"message","Paramètres invalides"}}, reqId));
                        continue;
                    }

                    std::string requesterRole = g_db->get_user_role_in_project(projectId, session->userId);
                    if (!can_manage_permissions(requesterRole)) {
                        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_UNAUTHORIZED"},{"message","Seul le propriétaire peut modifier les rôles"}}, reqId));
                        continue;
                    }

                    if (!g_db->user_has_access_to_project(projectId, targetUserId)) {
                        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_NOT_FOUND"},{"message","Membre introuvable dans ce projet"}}, reqId));
                        continue;
                    }

                    bool ok = false;

                    if (newRole == "owner") {
                        ok = g_db->transfer_project_ownership(projectId, session->userId, targetUserId);
                    } 
                    
                    else {
                        if (targetUserId == session->userId) {
                            send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_CONFLICT"},{"message","Le propriétaire ne peut pas se rétrograder lui-même ici"}}, reqId));
                            continue;
                        }
                        ok = g_db->update_project_member_role(projectId, targetUserId, newRole);
                    }

                    if (!ok) {
                        send_to_session(session, make_message("err.project", json{{"message","Impossible de modifier le rôle"}}, reqId));
                        continue;
                    }

                    auto members = g_db->get_project_members(projectId);

                    //1) Reponse a la requête
                    send_to_session(session, make_message("res.project.member.role_updated",
                        json{
                            {"success_state", true},
                            {"projectId", projectId},
                            {"targetUserId", targetUserId},
                            {"role", newRole}
                        }, reqId));

                    //2) Broadcast / evenements construits une seule fois
                    auto evtMembers = make_message("evt.project.members.updated",
                        json{
                            {"projectId", projectId},
                            {"members", members}
                        });

                    auto evtListChanged = make_message("evt.project.list.changed",
                        json{
                            {"projectId", projectId}
                        });

                    // 3) notifier le demandeur
                    send_to_session(session, evtMembers);
                    send_to_session(session, evtListChanged);

                    // 4) notifier les autres membres
                    broadcast_to_project_members(projectId, evtMembers, session->id);
                    broadcast_to_project_members(projectId, evtListChanged, session->id);

                    continue;
                }


                // ----------------------------------------------------------------
                // REMOVE MEMBER FROM PROJECT
                // ----------------------------------------------------------------
                if (type == "req.project.member.remove") {
                    int projectId    = payload.value("projectId", 0);
                    int targetUserId = payload.value("targetUserId", 0);

                    if (projectId <= 0 || targetUserId <= 0) {
                        send_to_session(session, make_message("err.invalid_payload", json{{"code","ERR_INVALID_PAYLOAD"},{"message","Paramètres invalides"}}, reqId));
                        continue;
                    }

                    std::string requesterRole = g_db->get_user_role_in_project(projectId, session->userId);
                    if (!can_manage_permissions(requesterRole)) {
                        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_UNAUTHORIZED"},{"message","Seul le propriétaire peut retirer un membre"}}, reqId));
                        continue;
                    }

                    if (targetUserId == session->userId) {
                        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_CONFLICT"},{"message","Le propriétaire ne peut pas se supprimer lui-même"}}, reqId));
                        continue;
                    }

                    std::string targetRole = g_db->get_user_role_in_project(projectId, targetUserId);
                    if (targetRole.empty()) {
                        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_NOT_FOUND"},{"message","Membre introuvable"}}, reqId));
                        continue;
                    }

                    if (targetRole == "owner" && g_db->count_project_owners(projectId) <= 1) {
                        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_CONFLICT"},{"message","Impossible de supprimer le dernier propriétaire"}}, reqId));
                        continue;
                    }

                    bool ok = g_db->remove_project_member(projectId, targetUserId);
                    if (!ok) {
                        send_to_session(session, make_message("err.project", json{{"message","Impossible de supprimer ce membre"}}, reqId));
                        continue;
                    }

                    auto members = g_db->get_project_members(projectId);

                    send_to_session(session, make_message("res.project.member.removed",
                        json{
                            {"success_state", true},
                            {"projectId", projectId},
                            {"targetUserId", targetUserId}
                        }, reqId));


                
                    send_to_user(targetUserId,                                                // prévenir directement l'utilisateur retiré
                        make_message("evt.project.list.changed",
                        json{
                        {"projectId", projectId}
                        })
                    );

                    broadcast_to_project_members(                                               // prévenir les membres restants du meme projet
                        projectId,
                        make_message("evt.project.members.updated",
                            json{
                                {"projectId", projectId},
                                {"members", members}
                            })
                    );

                    broadcast_to_project_members(
                        projectId,
                        make_message("evt.project.list.changed",
                            json{
                                {"projectId", projectId}
                            })
                    );

                    continue;
                }


                // ----------------------------------------------------------------
                // LEAVE PROJECT
                // ----------------------------------------------------------------
                if (type == "req.project.member.leave") {
                    int projectId    = payload.value("projectId", 0);
                    int targetUserId = payload.value("targetUserId", 0);

                    if (projectId <= 0 || targetUserId <= 0) {
                        send_to_session(session, make_message("err.invalid_payload", json{{"code","ERR_INVALID_PAYLOAD"},{"message","Paramètres invalides"}}, reqId));
                        continue;
                    }

                    std::string requesterRole = g_db->get_user_role_in_project(projectId, session->userId);

                    // std::string targetRole = g_db->get_user_role_in_project(projectId, targetUserId);        MAUVAIS, FAILLE DE SECURITE
        

                    if (requesterRole == "owner" && g_db->count_project_owners(projectId) <= 1) {
                        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_CONFLICT"},{"message"," Le dernier propriétaire ne peut pas quitter le projet"}}, reqId));
                        continue;
                    }

                    if (requesterRole.empty()) {
                        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_NOT_FOUND"},{"message","Membre introuvable"}}, reqId));
                        continue;
                    }

                    bool ok = g_db->remove_project_member(projectId, targetUserId);
                    if (!ok) {
                        send_to_session(session, make_message("err.project", json{{"message","Impossible de quitter le projet"}}, reqId));
                        continue;
                    }

                    auto members = g_db->get_project_members(projectId);

                    send_to_session(session, make_message("res.project.member.left",
                        json{
                            {"success_state", true},
                            // {"projectId", projectId},                                               //NO NEED TO SEND PROJECTID AND TARGETUSERID
                            // {"targetUserId", targetUserId}
                        }, reqId));


                
                    send_to_user(targetUserId,                                                // prévenir directement l'utilisateur retiré  (lui enlever le projet de sa liste)
                        make_message("evt.project.list.changed",
                        json{
                        // {"projectId", projectId}
                        })
                    );

                    //
                    broadcast_to_project_members(                                               // prévenir les membres restants du meme projet
                        projectId,
                        make_message("evt.project.members.updated",
                            json{
                                // {"projectId", projectId},
                                {"members", members}
                            })
                    );

                    //update project list chez tout le monde
                    broadcast_to_project_members(
                        projectId,
                        make_message("evt.project.list.changed",
                            json{
                                {"projectId", projectId}    
                            })
                    );

                    continue;
                }

                // ----------------------------------------------------------------
                // DUPLICATE PROJECT
                // ----------------------------------------------------------------
                if (type == "req.project.duplicate") {
                    int projectId = payload.value("projectId", 0);

                    if (projectId <= 0) {
                        send_to_session(session, make_message(
                            "err.invalid_payload",
                            json{
                                {"code", "ERR_INVALID_PAYLOAD"},
                                {"message", "projectId invalide"}
                            },
                            reqId
                        ));
                        continue;
                    }

                    std::string role = g_db->get_user_role_in_project(projectId, session->userId);
                    if (role.empty()) {                                                                    //CAS OU L'UTILISATEUR N'EST PAS DANS LE PROJET ////A MODIFIER////
                        send_to_session(session, make_message(
                            "err.operation_failed",
                            json{
                                {"code", "ERR_UNAUTHORIZED"},
                                {"message", "Vous n'avez pas accès à ce projet"}
                            },
                            reqId
                        ));
                        continue;
                    }

                    int newProjectId = g_db->duplicate_project(projectId, session->userId);

                    if (newProjectId < 0) {
                        send_to_session(session, make_message(
                            "err.project",
                            json{
                                {"success_state", false},
                                {"message", "Impossible de dupliquer le projet"}                        //potentiellement modifier la structure du message erreur !!!!
                            },
                            reqId
                        ));
                        continue;
                    }

                    else{
                        send_to_session(session, make_message(
                        "res.project.duplicated",
                        json{
                            {"success_state", true},
                            {"projectId", newProjectId}
                        },
                        reqId
                        ));

                    send_to_session(session, make_message(
                        "evt.project.list.changed",
                        json{
                            {"projectId", newProjectId},
                            {"action", "duplicated"}
                        }
                        ));
                    }
                    continue;
                }



                // ----------------------------------------------------------------
                // SHARE PROJECT
                // ----------------------------------------------------------------
                if (type == "req.project.share") {
                    int userId = payload["userId"].get<int>();
                    int projectId = payload["projectId"].get<int>();
                    std::string new_role = payload.value("role","");

                    // verify that the user can send this type of invite
                    // fonction qui verif si user = proprio, sinon verif que le role attribué est designer, et verif que role = userId role, sinon ok
                    if (!g_db->verif_role(userId,projectId,new_role)){
                        send_to_session(session, make_message("err.project",
                            json{ {"message","requete nécessite + grande authorité"} }, reqId));
                        continue;
                    }
                    // generate and add new unique code to share_code table, along role and projectId
                    std::string code = g_db->add_code(projectId,new_role);
                    if (code.size() == 8) { // code's length is always 8 characters
                        send_to_session(session, make_message("res.project.shared",
                            json{ {"code", code} }, reqId));
                    } else {
                        send_to_session(session, make_message("err.project",
                            json{ {"message","Erreur lors du partage"} }, reqId));
                    }
                    continue;
                }

                // ----------------------------------------------------------------
                // JOIN PROJECT MEMBER LIST
                // ----------------------------------------------------------------

                if (type == "req.member.join"){
                    int userId = payload["userId"].get<int>();
                    std::string code = payload.value("code","");
                    int projectId;
                    if ((projectId = g_db->check_used_code(code)) == -1){
                        send_to_session(session, make_message("err.project",
                            json{ {"message","Code invalide"} }, reqId));
                        continue;
                    }

                    if (!g_db->valid_user(userId,projectId)){
                        bool success = g_db->add_project_member(userId,code);
                        if(success){
                            send_to_session(session, make_message("member.joined",
                            json{ {"message","Successfuly joined"} }, reqId));
                        }
                        else{
                            send_to_session(session, make_message("err.project",
                            json{ {"message","Erreur critique de la base de données"} }, reqId));
                        }
                    }
                    else{
                        send_to_session(session, make_message("err.project",
                            json{ {"message","Vous faites déja partie du projet"} }, reqId));
                    }
                    continue;
                }

                // ----------------------------------------------------------------
                // CREATE LAYER  <-- NOUVEAU HANDLER
                // ----------------------------------------------------------------
                if (type == "req.layer.create") {
                    std::string projectId;

                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        projectId = session->currentProjectId;
                    }

                    if (projectId.empty()) {
                        send_to_session(session, make_message("err.operation_failed",
                            json{ {"code","ERR_NO_PROJECT"},
                                  {"message","Rejoignez un projet d'abord"} }, reqId));
                        continue;
                    }

                    std::string layerId = payload.value("layerId", "");
                    std::string name    = payload.value("name", "");
                    std::string layerType = payload.value("layerType", "pixel");

                    if (layerId.empty()) {
                        send_to_session(session, make_message("err.layer",
                            json{ {"code","ERR_INVALID_PAYLOAD"},
                                  {"message","layerId manquant"} }, reqId));
                        continue;
                    }

                    if (!can_edit_project_content(session, std::stoi(projectId), reqId)) {
                        continue;
                    }

                    auto ps = get_project_state(projectId);
                    std::uint64_t seq = 0;
                    std::string   timestamp = current_timestamp_iso8601();
                    {
                        std::lock_guard<std::mutex> lk(ps->mtx);
                        ps->serverSeq += 1;
                        seq = ps->serverSeq;
                    }

                    g_db->save_event(projectId, layerId, "layer.create", payload.dump(), seq, timestamp);

                    // Notifier les autres clients du projet en temps réel
                    broadcast_to_room(projectId, make_message("evt.layer.created",
                        json{ {"projectId", projectId},
                              {"layerId",   layerId},
                              {"name",      name},
                              {"layerType", layerType},
                              {"userId",    session->userId},
                              {"username",  session->username} }
                    ), session->id);

                    send_to_session(session, make_message("res.layer.created",
                        json{ {"ok", true}, {"layerId", layerId}, {"serverSeq", seq} }, reqId));

                    std::cout << "Layer created (layerId=" << layerId
                              << ") project=" << projectId << "\n";
                    continue;
                }

                // ----------------------------------------------------------------
                // DELETE LAYER
                // ----------------------------------------------------------------
                if (type == "req.layer.delete") 
                {
                    std::string projectId;
                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        projectId = session->currentProjectId;
                    }

                    if (projectId.empty()) {
                        send_to_session(session, make_message("err.operation_failed",
                            json{ {"code","ERR_NO_PROJECT"},
                                  {"message","Rejoignez un projet d'abord"} }, reqId));
                        continue;
                    }

                    std::string layerId = payload.value("layerId", "");

                    if (layerId.empty()) {
                        send_to_session(session, make_message("err.layer",
                            json{ {"code","ERR_INVALID_PAYLOAD"},
                                  {"message","layerId manquant"} }, reqId));
                        continue;
                    }

                    if (!can_edit_project_content(session, std::stoi(projectId), reqId)) {
                        continue;
                    }

                    auto ps = get_project_state(projectId);
                    std::uint64_t seq = 0;
                    std::string   timestamp = current_timestamp_iso8601();
                    {
                        std::lock_guard<std::mutex> lk(ps->mtx);
                        ps->serverSeq += 1;
                        seq = ps->serverSeq;
                    }

                    g_db->save_event(projectId, layerId, "layer.delete", payload.dump(), seq, timestamp);

                    // Notifier les autres clients du projet en temps réel
                    broadcast_to_room(projectId, make_message("evt.layer.deleted",
                        json{ {"projectId", projectId},
                              {"layerId",   layerId},
                              {"userId",    session->userId},
                              {"username",  session->username} }
                    ), session->id);

                    send_to_session(session, make_message("res.layer.deleted",
                        json{ {"ok", true}, {"layerId", layerId}, {"serverSeq", seq} }, reqId));

                    std::cout << "Layer deleted (layerId=" << layerId
                              << ") project=" << projectId << "\n";
                    continue;
                }

                //----------------------------------------------------------------
                // CHANGE PRIORITY LAYER
                //----------------------------------------------------------------
                if (type == "req.layer.priority") {
                    std::string projectId;
                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        projectId = session->currentProjectId;
                    }

                    if (projectId.empty()) {
                        send_to_session(session, make_message("err.operation_failed",
                            json{ {"code","ERR_NO_PROJECT"},
                                  {"message","Rejoignez un projet d'abord"} }, reqId));
                        continue;
                    }

                    std::string layerId = payload.value("layerId", "");
                    int newIndex        = payload.value("newIndex", -1);

                    if (layerId.empty()) {
                        send_to_session(session, make_message("err.layer",
                            json{ {"code","ERR_INVALID_PAYLOAD"},
                                  {"message","layerId manquant"} }, reqId));
                        continue;
                    }

                    if (newIndex < 0) {
                        send_to_session(session, make_message("err.layer",
                            json{ {"code","ERR_INVALID_PAYLOAD"},
                                  {"message","newIndex invalide"} }, reqId));
                        continue;
                    }

                    if (!can_edit_project_content(session, std::stoi(projectId), reqId)) {
                        continue;
                    }

                    auto ps = get_project_state(projectId);
                    std::uint64_t seq = 0;
                    std::string   timestamp = current_timestamp_iso8601();
                    {
                        std::lock_guard<std::mutex> lk(ps->mtx);
                        ps->serverSeq += 1;
                        seq = ps->serverSeq;
                    }

                    g_db->save_event(projectId, layerId, "layer.priority", payload.dump(), seq, timestamp);

                    broadcast_to_room(projectId, make_message("evt.layer.priority",
                        json{ {"projectId", projectId},
                              {"layerId",   layerId},
                              {"newIndex",  newIndex},
                              {"userId",    session->userId},
                              {"username",  session->username} }
                    ), session->id);

                    send_to_session(session, make_message("res.layer.priority",
                        json{ {"ok", true}, {"layerId", layerId}, {"serverSeq", seq} }, reqId));

                    std::cout << "Layer moved (layerId=" << layerId
                              << ", newIndex=" << newIndex
                              << ") project=" << projectId << "\n";
                    continue;
                }
                // ----------------------------------------------------------------
                // LAYER OFFSET
                // ----------------------------------------------------------------
                if (type == "req.layer.offset") {
                    std::string projectId;
                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        projectId = session->currentProjectId;
                    }

                    if (projectId.empty()) {
                        send_to_session(session, make_message("err.operation_failed",
                            json{ {"code","ERR_NO_PROJECT"},
                                  {"message","Rejoignez un projet d'abord"} }, reqId));
                        continue;
                    }

                    std::string layerId = payload.value("layerId", "");
                    int dx = payload.value("dx", 0);
                    int dy = payload.value("dy", 0);

                    if (layerId.empty()) {
                        send_to_session(session, make_message("err.layer",
                            json{ {"code","ERR_INVALID_PAYLOAD"},
                                  {"message","layerId manquant"} }, reqId));
                        continue;
                    }

                    if (!can_edit_project_content(session, std::stoi(projectId), reqId)) {
                        continue;
                    }

                    auto ps = get_project_state(projectId);
                    std::uint64_t seq = 0;
                    std::string   timestamp = current_timestamp_iso8601();
                    {
                        std::lock_guard<std::mutex> lk(ps->mtx);
                        ps->serverSeq += 1;
                        seq = ps->serverSeq;
                    }

                    g_db->save_event(projectId, layerId, "layer.offset", payload.dump(), seq, timestamp);

                    broadcast_to_room(projectId, make_message("evt.layer.offset",
                        json{ {"projectId", projectId},
                              {"layerId",   layerId},
                              {"dx",        dx},
                              {"dy",        dy},
                              {"userId",    session->userId},
                              {"username",  session->username} }
                    ), session->id);

                    send_to_session(session, make_message("res.layer.offset",
                        json{ {"ok", true}, {"layerId", layerId}, {"serverSeq", seq} }, reqId));

                    std::cout << "Layer offset (layerId=" << layerId
                              << ", dx=" << dx << ", dy=" << dy
                              << ") project=" << projectId << "\n";
                    continue;
                }

                // ----------------------------------------------------------------
                // LAYER VISIBILITY
                // ----------------------------------------------------------------
                if (type == "req.layer.visibility") {
                    std::string projectId;
                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        projectId = session->currentProjectId;
                    }

                    if (projectId.empty()) {
                        send_to_session(session, make_message("err.operation_failed",
                            json{ {"code","ERR_NO_PROJECT"},
                                  {"message","Rejoignez un projet d'abord"} }, reqId));
                        continue;
                    }

                    std::string layerId = payload.value("layerId", "");
                    bool visible = payload.value("visible", true);
                    if (layerId.empty()) {
                        send_to_session(session, make_message("err.layer",
                            json{ {"code","ERR_INVALID_PAYLOAD"},
                                  {"message","layerId manquant"} }, reqId));
                        continue;
                    }

                    auto ps = get_project_state(projectId);
                    std::uint64_t seq = 0;
                    std::string timestamp = current_timestamp_iso8601();
                    {
                        std::lock_guard<std::mutex> lk(ps->mtx);
                        ps->serverSeq += 1;
                        seq = ps->serverSeq;
                    }

                    g_db->save_event(projectId, layerId, "layer.visibility", payload.dump(), seq, timestamp);

                    broadcast_to_room(projectId, make_message("evt.layer.visibility",
                        json{ {"projectId", projectId},
                              {"layerId", layerId},
                              {"visible", visible},
                              {"userId", session->userId},
                              {"username", session->username} }
                    ), session->id);

                    send_to_session(session, make_message("res.layer.visibility",
                        json{ {"ok", true}, {"layerId", layerId}, {"serverSeq", seq} }, reqId));
                    continue;
                }

                // ----------------------------------------------------------------
                // LAYER BITMAP REPLACE
                // ----------------------------------------------------------------
                if (type == "req.layer.bitmap.replace") {
                    std::string projectId;
                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        projectId = session->currentProjectId;
                    }

                    if (projectId.empty()) {
                        send_to_session(session, make_message("err.operation_failed",
                            json{ {"code","ERR_NO_PROJECT"},
                                  {"message","Rejoignez un projet d'abord"} }, reqId));
                        continue;
                    }

                    std::string layerId = payload.value("layerId", "");
                    std::string imagePngBase64 = payload.value("imagePngBase64", "");
                    if (layerId.empty() || imagePngBase64.empty()) {
                        send_to_session(session, make_message("err.layer",
                            json{ {"code","ERR_INVALID_PAYLOAD"},
                                  {"message","layerId ou imagePngBase64 manquant"} }, reqId));
                        continue;
                    }

                    auto ps = get_project_state(projectId);
                    std::uint64_t seq = 0;
                    std::string timestamp = current_timestamp_iso8601();
                    {
                        std::lock_guard<std::mutex> lk(ps->mtx);
                        ps->serverSeq += 1;
                        seq = ps->serverSeq;
                    }

                    g_db->save_event(projectId, layerId, "layer.bitmap.replace", payload.dump(), seq, timestamp);

                    broadcast_to_room(projectId, make_message("evt.layer.bitmap.replaced",
                        json{ {"projectId", projectId},
                              {"serverSeq", seq},
                              {"userId", session->userId},
                              {"username", session->username},
                              {"bitmap", payload} }
                    ), session->id);

                    send_to_session(session, make_message("res.layer.bitmap.replaced",
                        json{ {"ok", true}, {"layerId", layerId}, {"serverSeq", seq} }, reqId));
                    continue;
                }
                
                // ----------------------------------------------------------------
                // LOCK LAYER
                // ----------------------------------------------------------------
                if (type == "req.layer.lock") {
                    std::string projectId;
                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        projectId = session->currentProjectId;
                    }

                    if (projectId.empty()) {
                        send_to_session(session, make_message("err.operation_failed",
                            json{{"code","ERR_NO_PROJECT"},{"message","Rejoignez un projet d'abord"}}, reqId));
                        continue;
                    }

                    // Vérification du rôle : les viewers ne peuvent pas verrouiller
                    std::string role = g_db->get_user_role_in_project(std::stoi(projectId), session->userId);

                    if (!can_edit_project_content(session, std::stoi(projectId), reqId)) {
                        continue;
                    }

                    std::string layerId = payload.value("layerId", "");
                    if (layerId.empty()) {
                        send_to_session(session, make_message("err.layer",
                            json{{"code","ERR_INVALID_PAYLOAD"},{"message","layerId manquant"}}, reqId));
                        continue;
                    }

                    auto ps = get_project_state(projectId);
                    std::uint64_t seq = 0;
                    std::string   timestamp = current_timestamp_iso8601();
                    {
                        std::lock_guard<std::mutex> lk(ps->mtx);
                        ps->serverSeq += 1;
                        seq = ps->serverSeq;
                    }

                    json lockPayload = {
                        {"layerId",  layerId},
                        {"userId",   session->userId},
                        {"username", session->username}
                    };
                    g_db->save_event(projectId, layerId, "layer.lock", lockPayload.dump(), seq, timestamp);

                    // Broadcast à tous les clients du projet (y compris l'émetteur pour confirmation)
                    std::string broadcastMsg = make_message("evt.layer.locked",
                        json{{"projectId", projectId},
                            {"layerId",   layerId},
                            {"userId",    session->userId},
                            {"username",  session->username},
                            {"serverSeq", seq}});

                    send_to_session(session, broadcastMsg); // confirmation à l'émetteur
                    broadcast_to_room(projectId, broadcastMsg, session->id);

                    std::cout << "Layer locked (layerId=" << layerId
                            << ") by user=" << session->username << "\n";
                    continue;
                }

                // ----------------------------------------------------------------
                // UNLOCK LAYER
                // ----------------------------------------------------------------
                if (type == "req.layer.unlock") {
                    std::string projectId;
                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        projectId = session->currentProjectId;
                    }

                    if (projectId.empty()) {
                        send_to_session(session, make_message("err.operation_failed",
                            json{{"code","ERR_NO_PROJECT"},{"message","Rejoignez un projet d'abord"}}, reqId));
                        continue;
                    }

                    std::string layerId = payload.value("layerId", "");
                    if (layerId.empty()) {
                        send_to_session(session, make_message("err.layer",
                            json{{"code","ERR_INVALID_PAYLOAD"},{"message","layerId manquant"}}, reqId));
                        continue;
                    }

                    if (!can_edit_project_content(session, std::stoi(projectId), reqId)) {
                        continue;
                    }
                    
                    // Les owners peuvent forcer le déverrou, les editors/autres seulement leur propre verrou
                    std::string role = g_db->get_user_role_in_project(std::stoi(projectId), session->userId);
                    bool forceUnlock = (role == "owner");

                    auto ps = get_project_state(projectId);
                    std::uint64_t seq = 0;
                    std::string   timestamp = current_timestamp_iso8601();
                    {
                        std::lock_guard<std::mutex> lk(ps->mtx);
                        ps->serverSeq += 1;
                        seq = ps->serverSeq;
                    }

                    // On passe userId pour que le client puisse vérifier côté client aussi
                    json unlockPayload = {
                        {"layerId",     layerId},
                        {"userId",      session->userId},
                        {"forceUnlock", forceUnlock}
                    };
                    g_db->save_event(projectId, layerId, "layer.unlock", unlockPayload.dump(), seq, timestamp);

                    std::string broadcastMsg = make_message("evt.layer.unlocked",
                        json{{"projectId",   projectId},
                            {"layerId",     layerId},
                            {"userId",      session->userId},
                            {"forceUnlock", forceUnlock},
                            {"serverSeq",   seq}});

                    send_to_session(session, broadcastMsg);
                    broadcast_to_room(projectId, broadcastMsg, session->id);

                    std::cout << "Layer unlocked (layerId=" << layerId
                            << ") by user=" << session->username
                            << (forceUnlock ? " [FORCED]" : "") << "\n";
                    continue;
                }


                // ----------------------------------------------------------------
                // PROJECT SPRITES SYNC
                // ----------------------------------------------------------------
                if (type == "req.project.sprites.sync") {
                    std::string projectId;
                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        projectId = session->currentProjectId;
                    }

                    if (projectId.empty()) {
                        send_to_session(session, make_message("err.operation_failed",
                            json{ {"code","ERR_NO_PROJECT"},
                                  {"message","Rejoignez un projet d'abord"} }, reqId));
                        continue;
                    }

                    const bool hasSprites = payload.contains("sprites") && payload["sprites"].is_array();
                    if (!hasSprites) {
                        send_to_session(session, make_message("err.invalid_payload",
                            json{ {"code","ERR_INVALID_PAYLOAD"},
                                  {"message","payload.sprites manquant ou invalide"} }, reqId));
                        continue;
                    }

                    auto ps = get_project_state(projectId);
                    std::uint64_t seq = 0;
                    std::string timestamp = current_timestamp_iso8601();
                    {
                        std::lock_guard<std::mutex> lk(ps->mtx);
                        ps->serverSeq += 1;
                        seq = ps->serverSeq;
                    }

                    const std::string pseudoLayerId = "__project_sprites__";
                    g_db->save_event(projectId, pseudoLayerId, "project.sprites.sync", payload.dump(), seq, timestamp);

                    broadcast_to_room(projectId, make_message("evt.project.sprites.synced",
                        json{ {"projectId", projectId},
                              {"serverSeq", seq},
                              {"userId", session->userId},
                              {"username", session->username},
                              {"library", payload} }
                    ), session->id);

                    send_to_session(session, make_message("res.project.sprites.synced",
                        json{ {"ok", true}, {"serverSeq", seq} }, reqId));
                    continue;
                }

                // ----------------------------------------------------------------
                // PIXEL BRUSH STROKE
                // ----------------------------------------------------------------
                if (type == "req.pixel.brush.stroke") {
                    std::string projectId;

                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        projectId = session->currentProjectId;
                    }

                    if (projectId.empty()) {
                        send_to_session(session, make_message("err.operation_failed",
                            json{ {"code","ERR_NO_PROJECT"},
                                  {"message","Rejoignez un projet d'abord"} }, reqId));
                        continue;
                    }

                    if (!can_edit_project_content(session, std::stoi(projectId), reqId)) {
                        continue;
                    }

                    auto ps = get_project_state(projectId);
                    std::uint64_t seq = 0;
                    std::string   timestamp = current_timestamp_iso8601();
                    {
                        std::lock_guard<std::mutex> lk(ps->mtx);
                        ps->serverSeq += 1;
                        seq = ps->serverSeq;
                    }

                    std::string layerId = payload.value("layerId", "default_layer");
                    g_db->save_event(projectId, layerId, "pixel.brush.stroke", payload.dump(), seq, timestamp);

                    broadcast_to_room(projectId, make_message("evt.pixel.stroke.applied",
                        json{ {"projectId",  projectId},
                              {"serverSeq",  seq},
                              {"fromConnId", session->id},
                              {"userId",     session->userId},
                              {"stroke",     payload} }
                    ), session->id);

                    send_to_session(session, make_message("res.pixel.stroke.accepted",
                        json{ {"ok", true}, {"serverSeq", seq} }, reqId));

                    std::cout << "Saved stroke (seq=" << seq << ") project=" << projectId << "\n";
                    continue;
                }

                // ----------------------------------------------------------------
                // OBJECT SPRITE PLACE
                // ----------------------------------------------------------------
                
                if (type == "req.object.sprite.place") {
                    std::string projectId;
                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        projectId = session->currentProjectId;
                    }

                    if (projectId.empty()) {
                        send_to_session(session, make_message("err.operation_failed",
                            json{ {"code","ERR_NO_PROJECT"},
                                  {"message","Rejoignez un projet d'abord"} }, reqId));
                        continue;
                    }

                    if (!can_edit_project_content(session, std::stoi(projectId), reqId)) {
                        continue;
                    }

                    std::string layerId = payload.value("layerId", "");
                    int spriteIndex = payload.value("spriteIndex", -1);

                    std::string imagePngBase64 = payload.value("imagePngBase64", "");
                    const bool hasSpriteIndex = (spriteIndex >= 0);
                    const bool hasInlineImage = !imagePngBase64.empty();
                    if (layerId.empty() || (!hasSpriteIndex && !hasInlineImage)) {
                        send_to_session(session, make_message("err.invalid_payload",
                            json{ {"code","ERR_INVALID_PAYLOAD"},
                                  {"message","layerId ou manquant ou sprite absent (spriteIndex/imagePngBase64)"} }, reqId));
                        continue;
                    }

                    auto ps = get_project_state(projectId);
                    std::uint64_t seq = 0;
                    std::string   timestamp = current_timestamp_iso8601();
                    {
                        std::lock_guard<std::mutex> lk(ps->mtx);
                        ps->serverSeq += 1;
                        seq = ps->serverSeq;
                    }

                    g_db->save_event(projectId, layerId, "object.sprite.place", payload.dump(), seq, timestamp);

                    broadcast_to_room(projectId, make_message("evt.object.sprite.placed",
                        json{ {"projectId",  projectId},
                              {"serverSeq",  seq},
                              {"fromConnId", session->id},
                              {"userId",     session->userId},
                              {"sprite",     payload} }
                    ), session->id);

                    send_to_session(session, make_message("res.object.sprite.accepted",
                        json{ {"ok", true}, {"serverSeq", seq} }, reqId));

                    std::cout << "Saved object sprite placement (seq=" << seq
                              << ") project=" << projectId << "\n";
                    continue;
                }

                // ----------------------------------------------------------------
                // OBJECT SELECTION MOVE
                // ----------------------------------------------------------------
                if (type == "req.object.selection.move") {
                    std::string projectId;
                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        projectId = session->currentProjectId;
                    }

                    if (projectId.empty()) {
                        send_to_session(session, make_message("err.operation_failed",
                            json{ {"code","ERR_NO_PROJECT"},
                                  {"message","Rejoignez un projet d'abord"} }, reqId));
                        continue;
                    }

                    std::string layerId = payload.value("layerId", "");
                    bool hasObjectIds = payload.contains("objectIds") && payload["objectIds"].is_array();
                    bool hasDx = payload.contains("dx") && payload["dx"].is_number_integer();
                    bool hasDy = payload.contains("dy") && payload["dy"].is_number_integer();

                    if (layerId.empty() || !hasObjectIds || !hasDx || !hasDy) {
                        send_to_session(session, make_message("err.invalid_payload",
                            json{ {"code","ERR_INVALID_PAYLOAD"},
                                  {"message","layerId, objectIds, dx ou dy manquant"} }, reqId));
                        continue;
                    }

                    if (!can_edit_project_content(session, std::stoi(projectId), reqId)) {
                        continue;
                    }

                    auto ps = get_project_state(projectId);
                    std::uint64_t seq = 0;
                    std::string   timestamp = current_timestamp_iso8601();
                    {
                        std::lock_guard<std::mutex> lk(ps->mtx);
                        ps->serverSeq += 1;
                        seq = ps->serverSeq;
                    }

                    g_db->save_event(projectId, layerId, "object.selection.move", payload.dump(), seq, timestamp);

                    broadcast_to_room(projectId, make_message("evt.object.selection.moved",
                        json{ {"projectId",  projectId},
                              {"serverSeq",  seq},
                              {"fromConnId", session->id},
                              {"userId",     session->userId},
                              {"move",       payload} }
                    ), session->id);

                    send_to_session(session, make_message("res.object.selection.moved",
                        json{ {"ok", true}, {"serverSeq", seq} }, reqId));

                    std::cout << "Saved object selection move (seq=" << seq
                              << ") project=" << projectId << "\n";
                    continue;
                }

                // ----------------------------------------------------------------
                // OBJECT SELECTION DELETE
                // ----------------------------------------------------------------
                if (type == "req.object.selection.delete") {
                    std::string projectId;

                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        projectId = session->currentProjectId;
                    }

                    if (projectId.empty()) {
                        send_to_session(session, make_message("err.operation_failed",
                            json{ {"code","ERR_NO_PROJECT"},
                                  {"message","Rejoignez un projet d'abord"} }, reqId));
                        continue;
                    }

                    std::string layerId = payload.value("layerId", "");
                    const bool hasObjectIds = payload.contains("objectIds") && payload["objectIds"].is_array() && !payload["objectIds"].empty();

                    if (layerId.empty() || !hasObjectIds) {
                        send_to_session(session, make_message("err.invalid_payload",
                            json{ {"code","ERR_INVALID_PAYLOAD"},
                                  {"message","layerId ou objectIds manquant"} }, reqId));
                        continue;
                    }

                    if (!can_edit_project_content(session, std::stoi(projectId), reqId)) {
                        continue;
                    }

                    auto ps = get_project_state(projectId);
                    std::uint64_t seq = 0;
                    std::string   timestamp = current_timestamp_iso8601();
                    {
                        std::lock_guard<std::mutex> lk(ps->mtx);
                        ps->serverSeq += 1;
                        seq = ps->serverSeq;
                    }

                    g_db->save_event(projectId, layerId, "object.selection.delete", payload.dump(), seq, timestamp);

                    broadcast_to_room(projectId, make_message("evt.object.selection.deleted",
                        json{ {"projectId",  projectId},
                              {"serverSeq",  seq},
                              {"fromConnId", session->id},
                              {"userId",     session->userId},
                              {"deletion",   payload} }
                    ), session->id);

                    send_to_session(session, make_message("res.object.selection.deleted",
                        json{ {"ok", true}, {"serverSeq", seq} }, reqId));

                    std::cout << "Saved object selection delete (seq=" << seq
                              << ") project=" << projectId << "\n";
                    continue;
                }

                // ----------------------------------------------------------------
                // PROJECT UNDO
                // ----------------------------------------------------------------
                if (type == "req.project.undo") {
                    std::string projectId;
                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        projectId = session->currentProjectId;
                    }

                    if (projectId.empty()) {
                        send_to_session(session, make_message("err.operation_failed",
                            json{{"code","ERR_NO_PROJECT"},
                                 {"message","Rejoignez un projet d'abord"}}, reqId));
                        continue;
                    }

                    if (!can_edit_project_content(session, std::stoi(projectId), reqId)) {
                        continue;
                    }

                    const auto history = g_db->load_events(projectId);
                    std::unordered_set<std::string> alreadyUndoneTxnIds;
                    for (const auto& evt : history) {
                        if (!evt.contains("payload") || !evt["payload"].is_object()) {
                            continue;
                        }

                        const json& evtPayload = evt["payload"];
                        if (evtPayload.value("_generatedByUndo", false)) {
                            const std::string undoOfTxnId = payload_string_value(evtPayload, "_undoOfTxnId");
                            if (!undoOfTxnId.empty()) {
                                alreadyUndoneTxnIds.insert(undoOfTxnId);
                            }
                        }
                    }

                    std::string targetTxnId;
                    for (auto it = history.rbegin(); it != history.rend(); ++it) {
                        if (!it->contains("payload") || !(*it)["payload"].is_object()) {
                            continue;
                        }

                        const json& evtPayload = (*it)["payload"];
                        if (evtPayload.value("_generatedByUndo", false)) {
                            continue;
                        }

                        const std::string txnId = payload_string_value(evtPayload, "_txnId");
                        if (txnId.empty()) {
                            continue;
                        }

                        if (alreadyUndoneTxnIds.find(txnId) != alreadyUndoneTxnIds.end()) {
                            continue;
                        }

                        targetTxnId = txnId;
                        break;
                    }

                    if (targetTxnId.empty()) {
                        send_to_session(session, make_message("err.project.undo",
                            json{{"code","ERR_NOTHING_TO_UNDO"},
                                 {"message","Aucune action annulable trouvée"}}, reqId));
                        continue;
                    }

                    std::vector<json> transactionEvents;
                    for (const auto& evt : history) {
                        if (!evt.contains("payload") || !evt["payload"].is_object()) {
                            continue;
                        }

                        const json& evtPayload = evt["payload"];
                        if (evtPayload.value("_generatedByUndo", false)) {
                            continue;
                        }

                        if (payload_string_value(evtPayload, "_txnId") == targetTxnId) {
                            transactionEvents.push_back(evt);
                        }
                    }

                    if (transactionEvents.empty()) {
                        send_to_session(session, make_message("err.project.undo",
                            json{{"code","ERR_NOTHING_TO_UNDO"},
                                 {"message","Transaction introuvable"}}, reqId));
                        continue;
                    }

                    const std::string undoTxnId = make_undo_txn_id(session->id);
                    std::size_t generatedEvents = 0;

                    for (auto evtIt = transactionEvents.rbegin(); evtIt != transactionEvents.rend(); ++evtIt) {
                        const json& evtPayload = (*evtIt)["payload"];
                        if (!evtPayload.contains("_undo") || !evtPayload["_undo"].is_array()) {
                            continue;
                        }

                        for (const auto& cmdValue : evtPayload["_undo"]) {
                            if (!cmdValue.is_object()) {
                                continue;
                            }

                            const std::string inverseType = cmdValue.value("type", "");
                            if (inverseType.empty() || !cmdValue.contains("payload") || !cmdValue["payload"].is_object()) {
                                continue;
                            }

                            json inversePayload = cmdValue["payload"];
                            inversePayload["_generatedByUndo"] = true;
                            inversePayload["_undoOfTxnId"] = targetTxnId;
                            inversePayload["_txnId"] = undoTxnId;

                            if (save_and_broadcast_event(projectId, inverseType, inversePayload, session, 0)) {
                                ++generatedEvents;
                            }
                        }
                    }

                    if (generatedEvents == 0) {
                        send_to_session(session, make_message("err.project.undo",
                            json{{"code","ERR_NOTHING_TO_UNDO"},
                                 {"message","La dernière action ne contient pas d'inverse exploitable"}}, reqId));
                        continue;
                    }

                    send_to_session(session, make_message("res.project.undo",
                        json{{"ok", true},
                             {"undoneTxnId", targetTxnId},
                             {"generatedEvents", generatedEvents}}, reqId));
                    continue;
                }

                // ----------------------------------------------------------------
                // SEND MESSAGE
                // ----------------------------------------------------------------
                if (type == "req.chat.message.send"){
                    /*needs message content,
                        date of sending,
                        user id,
                        project id.*/
                    std::string textmessage = payload.value("message","");
                    std::string time = payload.value("time","");
                    int userId = payload["userId"].get<int>();
                    int projectId = payload["projectId"].get<int>();
                    if (textmessage.size() <= 0){
                        /*erreur msg invalide*/
                        send_to_session(session,make_message("err.invalid.message",
                            json{{"message","invalid message length"}}, reqId));
                        continue;
                    }
                    //modif verif_role pour l'utiliser ici
                    if (!g_db->valid_user(userId,projectId)){
                        /*erreur utilisateur invalide*/
                        send_to_session(session,make_message("err.invalid.user",
                            json{{"message","invalid user, you cannot send messages in this project"}},
                                 reqId));
                        continue;
                    }
                    // Add new message to the chat_message table
                    if (g_db->add_message(userId,projectId,textmessage,time)){
                        send_to_session(session,make_message("chat.message.sent",
                            json{{"message","message successfuly sent"}}, reqId));

                    } else {
                        send_to_session(session,make_message("err.chat.message.send",
                            json{{"message","message failed to send"}}, reqId));
                    }
                    continue;
                }
                

                // ----------------------------------------------------------------
                // SHOW MESSAGES
                // ----------------------------------------------------------------
                if (type == "req.chat.message.show"){
                    int userId = payload["userId"].get<int>();
                    int projectId = payload["projectId"].get<int>();
                    if (!g_db->valid_user(userId,projectId)){
                        send_to_session(session,make_message("err.invalid.user", 
                            json{{"message","invalid user, you cannot access the chat in this project"}},
                            reqId));
                        continue;
                    }
                    std::vector<ChatMessage> messageList =  g_db->show_messages(projectId);
                    send_to_session(session,make_message("message.shown",
                        json{{"contents",messageList}},reqId));
                    continue;
                }
                
                // ----------------------------------------------------------------
                // Type inconnu
                // ----------------------------------------------------------------
                send_to_session(session, make_message("err.invalid_payload",
                    json{ {"code","ERR_INVALID_PAYLOAD"},
                          {"message","Type de message inconnu: " + type} }, reqId));

            } catch (const std::exception& e) {
                send_to_session(session, make_message("err.invalid_payload",
                    json{ {"code","ERR_INVALID_PAYLOAD"},
                          {"message","JSON invalide"},
                          {"details", e.what()} },
                    reqId
                ));
            }
        }

    } catch (const std::exception& e) {
        std::cerr << "Session exception (connId=" << session->id << "): " << e.what() << "\n";
    }

    // ---- Nettoyage a la deconnexion ----
    std::string leftProject;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        leftProject = session->currentProjectId;
        leave_current_room_locked(session);
        g_sessions.erase(session->id);
    }

    if (!leftProject.empty()) {
        broadcast_to_room(leftProject, make_message("evt.presence.leave",
            json{ {"projectId", leftProject},
                  {"connId",    session->id},
                  {"userId",    session->userId},
                  {"username",  session->username},
                  {"reason",    "disconnect"} }
        ), session->id);
    }

    std::cout << "Session ended (connId=" << session->id << ")\n";
}

// ============================================================================
// AUTOSAVE THREAD
// ============================================================================

static std::atomic<bool> g_autosave_running{ true };

static void autosave_thread() {
    std::cout << " Autosave thread started (every 60 seconds)\n";
    while (g_autosave_running) {
        std::this_thread::sleep_for(std::chrono::seconds(60));
        if (!g_autosave_running) break;

        std::lock_guard<std::mutex> lk(g_projectsMutex);
        for (const auto& [projectId, ps] : g_projects) {
            int count = g_db->count_events(projectId);
            std::cout << " Autosave: project " << projectId
                      << " has " << count << " events"
                      << " (currentSeq=" << ps->serverSeq << ")\n";
        }
    }
    std::cout << "Autosave thread stopped\n";
}

// ============================================================================
// MAIN
// ============================================================================

int main() {
    try {
        g_db = std::make_unique<DatabaseManager>("project_data.db");

        std::thread autosave_worker(autosave_thread);

        asio::io_context ioc;
        tcp::endpoint    ep{ tcp::v4(), 9002 };
        tcp::acceptor    acceptor{ ioc };
        acceptor.open(ep.protocol());
        acceptor.set_option(asio::socket_base::reuse_address(true));
        acceptor.bind(ep);
        acceptor.listen();

        std::cout << " WebSocket server listening on ws://127.0.0.1:9002\n";
        std::cout << " Database: project_data.db\n";

        std::atomic<ConnId> nextConnId{ 1 };

        for (;;) {
            tcp::socket socket{ ioc };
            acceptor.accept(socket);

            std::cout << " TCP client connected from "
                      << socket.remote_endpoint().address().to_string()
                      << ":" << socket.remote_endpoint().port() << "\n";

            auto session   = std::make_shared<Session>(std::move(socket));
            session->id    = nextConnId++;

            {
                std::lock_guard<std::mutex> lk(g_stateMutex);
                g_sessions[session->id] = session;
            }

            std::thread(session_thread, session).detach();
        }

        g_autosave_running = false;
        autosave_worker.join();

    } catch (const std::exception& e) {
        std::cerr << " Fatal server error: " << e.what() << "\n";
        return 1;
    }
}
