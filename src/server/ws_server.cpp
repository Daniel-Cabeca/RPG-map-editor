#include <iostream>
#include <sstream>
#include <iomanip>
#include <chrono>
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

#include <sqlite3.h>
#include <nlohmann/json.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/websocket.hpp>
#include <boost/asio/ip/tcp.hpp>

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
    int id;
    std::string name;
};

void to_json(nlohmann::json& j, const ProjectMetaData& p) {
    j = nlohmann::json{ {"id", p.id}, {"name", p.name} };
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
            " name TEXT NOT NULL"
            ");"
        );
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
    int create_project(const std::string& name, int creatorId) {
        std::lock_guard<std::mutex> lock(db_mutex);
        if (name.empty()) return -1;

        // Utilise une transaction pour tout annuler en cas d'erreur
        exec_sql("BEGIN TRANSACTION;");
        
        // Premier Insert du nom du projet dans la table projects
        const char* sql1 = "INSERT INTO projects(name) VALUES (?);";
        sqlite3_stmt* stmt1 = nullptr;
        if (sqlite3_prepare_v2(db, sql1, -1, &stmt1, nullptr) != SQLITE_OK) {
            exec_sql("ROLLBACK;");
            std::cout<<"erreur 1er insert" << std::endl;
            return -1;
        }
        sqlite3_bind_text(stmt1, 1, name.c_str(), -1, SQLITE_TRANSIENT);
        
        if (sqlite3_step(stmt1) != SQLITE_DONE) {
            sqlite3_finalize(stmt1);
            exec_sql("ROLLBACK;");
            std::cout<<"erreur trjs 1er insert" << std::endl;
            return -1;
        }
        
        int projectId = (int)sqlite3_last_insert_rowid(db);
        sqlite3_finalize(stmt1);

        // 2eme insert du createur dans la table project_members
        const char* sql2 = "INSERT INTO project_members(project_id, user_id, role) VALUES (?, ?, 'creator');";
        sqlite3_stmt* stmt2 = nullptr;
        if (sqlite3_prepare_v2(db, sql2, -1, &stmt2, nullptr) != SQLITE_OK) {
            exec_sql("ROLLBACK;");
            std::cout<<"erreur 2eme insert" << std::endl;
            return -1;
        }
        sqlite3_bind_int(stmt2, 1, projectId);
        sqlite3_bind_int(stmt2, 2, creatorId);

        if (sqlite3_step(stmt2) != SQLITE_DONE) {
            sqlite3_finalize(stmt2);
            exec_sql("ROLLBACK;");
            std::cout<<"erreur tjrs 2eme insert" << std::endl;
            return -1;
        }

        sqlite3_finalize(stmt2);

        // ON rend les 2 insert permanents
        exec_sql("COMMIT;");
        
        return projectId;
    }

    std::vector<ProjectMetaData> get_project_list() {
        std::lock_guard<std::mutex> lock(db_mutex);
        std::vector<ProjectMetaData> projectList;
        const char* sql = "SELECT id, name FROM projects;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return projectList;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            ProjectMetaData project;
            project.id = sqlite3_column_int(stmt, 0);
            const unsigned char* nameText = sqlite3_column_text(stmt, 1);
            if (nameText) project.name = reinterpret_cast<const char*>(nameText);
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

/* Broadcast la modification de la liste des projets aux clients connectés */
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


static void leave_current_room_locked(const std::shared_ptr<Session>& session) {
    if (!session || session->currentProjectId.empty()) return;
    auto it = g_rooms.find(session->currentProjectId);
    if (it != g_rooms.end()) {
        it->second.erase(session->id);
        if (it->second.empty()) g_rooms.erase(it);
    }
    session->currentProjectId.clear();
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

            try {
                json in    = json::parse(raw);
                json reqId = in.contains("requestId") ? in["requestId"] : nullptr;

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
                    int creatorId    = payload["userId"].get<int>();
                    if (name.empty() || name.size() > 100) {
                        send_to_session(session, make_message("err.project",
                            json{ {"message","Nom de projet invalide (1-100 caracteres)"} }, reqId));
                        continue;
                    }
                    int projectId = g_db->create_project(name,creatorId);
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
                    auto projectList = g_db->get_project_list();
                    broadcast_to_all(make_message("res.project.list_ok", json{ {"projectList", projectList} }, reqId));        //Connid a mettre apres(pas obligatoire pr l'instant)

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
                    int id = payload["projectId"].get<int>();
                    bool ok = g_db->delete_project(id);
                    if (ok) {
                        send_to_session(session, make_message("res.project.deleted",
                            json{ {"success_state", true} }, reqId));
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
                    bool ok = g_db->rename_project(projectId, name);
                    if (ok) {
                        send_to_session(session, make_message("res.project.renamed",
                            json{ {"success_state", true} }, reqId));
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
                        send_to_session(session, make_message("err.invalid_payload",
                            json{ {"code","ERR_INVALID_PAYLOAD"},
                                  {"message","payload.projectId manquant"} }, reqId));
                        continue;
                    }

                    int projectIdInt      = payload["projectId"].get<int>();
                    std::string projectId = std::to_string(projectIdInt);

                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        leave_current_room_locked(session);
                        session->currentProjectId = projectId;
                        g_rooms[projectId].insert(session->id);
                    }

                    auto ps      = get_project_state(projectId);
                    auto history = g_db->load_events(projectId);

                    // send_to_session(session, make_message("res.project.join_ok",        // Pas besoin d'autre chose que projectId pour le client pour l'instant
                    //     json{ {"projectId", projectIdInt} }, reqId));

                    send_to_session(session, make_message("res.project.joined",         //
                        json{ {"projectId",  projectId},
                              {"currentSeq", ps->serverSeq},
                              {"eventCount", history.size()} }, reqId));

                    for (const auto& evt : history)
                        send_to_session(session, evt.dump());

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

                    std::string layerId = payload.value("layerId", "");
                    int spriteIndex = payload.value("spriteIndex", -1);

                    if (layerId.empty() || spriteIndex < 0) {
                        send_to_session(session, make_message("err.invalid_payload",
                            json{ {"code","ERR_INVALID_PAYLOAD"},
                                  {"message","layerId ou spriteIndex manquant"} }, reqId));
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
                // Type inconnu
                // ----------------------------------------------------------------
                send_to_session(session, make_message("err.invalid_payload",
                    json{ {"code","ERR_INVALID_PAYLOAD"},
                          {"message","Type de message inconnu: " + type} }, reqId));

            } catch (const std::exception& e) {
                send_to_session(session, make_message("err.invalid_payload",
                    json{ {"code","ERR_INVALID_PAYLOAD"},
                          {"message","JSON invalide"},
                          {"details", e.what()} }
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
