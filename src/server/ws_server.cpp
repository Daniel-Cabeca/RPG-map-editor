#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <nlohmann/json.hpp>
#include <sqlite3.h>

#include <iostream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <memory>
#include <mutex>
#include <atomic>
#include <thread>
#include <vector>
#include <chrono>
#include <sstream>
#include <iomanip>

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
    j["type"] = type;
    j["requestId"] = requestId;
    j["timestamp"] = current_timestamp_iso8601();
    j["payload"] = payload;
    return j.dump();
}

struct ProjectMetaData{
    int id;
    std::string name;
};

void to_json(nlohmann::json& j, const ProjectMetaData& p) {
    j = nlohmann::json{
        {"id", p.id},
        {"name", p.name}
    };
}
// ============================================================================
// DATABASE MANAGER (SQLite)
// ============================================================================

class DatabaseManager {
private:
    sqlite3* db = nullptr;
    std::mutex db_mutex;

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
        const char* sql =
            "CREATE TABLE IF NOT EXISTS events ("
            "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  project_id TEXT NOT NULL,"
            "  layer_id TEXT,"
            "  event_type TEXT NOT NULL,"
            "  payload TEXT NOT NULL,"
            "  server_seq INTEGER NOT NULL,"
            "  timestamp TEXT NOT NULL"
            ");"
            "CREATE INDEX IF NOT EXISTS idx_project ON events(project_id);"
            "CREATE INDEX IF NOT EXISTS idx_seq ON events(server_seq);"

            //  Creates user table in DB
            "CREATE TABLE IF NOT EXISTS users ("
            "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  username TEXT UNIQUE COLLATE NOCASE,"
            "  password TEXT NOT NULL"
            ");"
            // Creates project table in DB
            "CREATE TABLE IF NOT EXISTS projects ("
            "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  name TEXT NOT NULL"
            ");";

        char* err_msg = nullptr;
        int rc = sqlite3_exec(db, sql, nullptr, nullptr, &err_msg);
        if (rc != SQLITE_OK) {
            std::cerr << "SQL error (init_tables): " << err_msg << "\n";
            sqlite3_free(err_msg);
        }
        else {
            std::cout << " Tables initialized.\n";
        }
    }

    void save_event(const std::string& project_id,
        const std::string& layer_id,
        const std::string& event_type,
        const std::string& payload_json,
        uint64_t server_seq,
        const std::string& timestamp) {
        std::lock_guard<std::mutex> lock(db_mutex);
        if (!db) return;

        const char* sql = "INSERT INTO events (project_id, layer_id, event_type, payload, server_seq, timestamp) "
            "VALUES (?, ?, ?, ?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;

        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            std::cerr << "Failed to prepare statement: " << sqlite3_errmsg(db) << "\n";
            return;
        }

        sqlite3_bind_text(stmt, 1, project_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, layer_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, event_type.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 4, payload_json.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 5, server_seq);
        sqlite3_bind_text(stmt, 6, timestamp.c_str(), -1, SQLITE_TRANSIENT);

        if (sqlite3_step(stmt) != SQLITE_DONE) {
            std::cerr << "Failed to insert event: " << sqlite3_errmsg(db) << "\n";
        }

        sqlite3_finalize(stmt);
    }

    std::vector<json> load_events(const std::string& project_id, uint64_t after_seq = 0) {
        std::lock_guard<std::mutex> lock(db_mutex);
        std::vector<json> events;
        if (!db) return events;

        const char* sql = "SELECT event_type, payload, server_seq, timestamp FROM events "
            "WHERE project_id = ? AND server_seq > ? ORDER BY server_seq ASC;";
        sqlite3_stmt* stmt = nullptr;

        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            std::cerr << "Failed to prepare SELECT: " << sqlite3_errmsg(db) << "\n";
            return events;
        }

        sqlite3_bind_text(stmt, 1, project_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 2, after_seq);

        while (sqlite3_step(stmt) == SQLITE_ROW) {
            json evt;
            evt["type"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
            std::string payload_str = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            evt["payload"] = json::parse(payload_str);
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

        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            return 0;
        }

        sqlite3_bind_text(stmt, 1, project_id.c_str(), -1, SQLITE_TRANSIENT);
        int count = 0;
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            count = sqlite3_column_int(stmt, 0);
        }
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
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            if (sqlite3_column_type(stmt, 0) != SQLITE_NULL) {
                max_seq = sqlite3_column_int64(stmt, 0);
            }
        }


        sqlite3_finalize(stmt);
        return max_seq;
    }

    int signup_user(const std::string& username,const std::string& password){
        std::lock_guard<std::mutex> lock(db_mutex);
        const char* sql = "INSERT INTO users(username, password) VALUES (?, ?);";
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db,sql,-1,&stmt, nullptr) != SQLITE_OK) return -1;

        sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, password.c_str(), -1, SQLITE_TRANSIENT); 

        int result = -1;
        if (sqlite3_step(stmt) == SQLITE_DONE) {
            result = (int)sqlite3_last_insert_rowid(db);
        }
        sqlite3_finalize(stmt);
        return result;
    }
    int login_user(const std::string& username, const std::string& password){
        std::lock_guard<std::mutex> lock(db_mutex);
        const char* sql = "SELECT id FROM users WHERE username = ? AND password = ?;";
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return -1;

        sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, password.c_str(), -1, SQLITE_TRANSIENT);

        int id = -1;
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            id = sqlite3_column_int(stmt, 0);
        }

        sqlite3_finalize(stmt);
        return id;
    }
    int create_project(const std::string& name) {
        std::lock_guard<std::mutex> lock(db_mutex);


        //////////////////////////////////////////////////////////////////debug

        std::cout << "[DB] create_project(name='" << name << "')\n";    ///////////////////////////


        sqlite3_stmt* s = nullptr;
        sqlite3_prepare_v2(db, "SELECT sql FROM sqlite_master WHERE type='table' AND name='projects';", -1, &s, nullptr);
        if (sqlite3_step(s) == SQLITE_ROW) {
            std::cout << "[DB] projects DDL: " << sqlite3_column_text(s, 0) << "\n";
        }
        sqlite3_finalize(s);

///////////////////////////////////////////////////////////////////////////

        const char* sql = "INSERT INTO projects(name) VALUES (?)";
        sqlite3_stmt* stmt;

        if (name.empty()) return -1;

        int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);

        //////////////////////////////////debug
        std::cout << "[DB] stmt sql: " << sqlite3_sql(stmt) << "\n";
std::cout << "[DB] param_count=" << sqlite3_bind_parameter_count(stmt) << "\n";

int brc = sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_TRANSIENT);
std::cout << "[DB] bind rc=" << brc << "\n";
if (brc != SQLITE_OK) {
    std::cerr << "[DB] bind failed: " << sqlite3_errmsg(db) << "\n";
}
//////////////////////////////////////////////////////////////////////////
        if (rc != SQLITE_OK) {
            std::cerr << "[DB] prepare failed: " << sqlite3_errmsg(db) << "\n";
            return -1;
        }

        rc = sqlite3_step(stmt);
        if (rc != SQLITE_DONE) {
            std::cerr << "[DB] step failed: rc=" << rc << " msg=" << sqlite3_errmsg(db) << "\n";
            sqlite3_finalize(stmt);
            return -1;
        }

        int id = (int)sqlite3_last_insert_rowid(db);
        sqlite3_finalize(stmt);

        std::cout << "[DB] inserted id=" << id << "\n";                 ///////////////////////////////////
        return id;
            
    }

    std::vector<ProjectMetaData> get_project_list(){
        std::lock_guard<std::mutex> lock(db_mutex);
        std::vector<ProjectMetaData> projectList;

        const char* sql = "SELECT id,name FROM projects";
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return projectList;

        while (sqlite3_step(stmt) == SQLITE_ROW) {
            ProjectMetaData project;
            
            // Column 0 is 'id' (int)
            project.id = sqlite3_column_int(stmt, 0);
            
            // Column 1 is 'name' (text)
            const unsigned char* nameText = sqlite3_column_text(stmt, 1);
            if (nameText) {
                project.name = reinterpret_cast<const char*>(nameText);
            }
            projectList.push_back(project);
        }

        sqlite3_finalize(stmt);        
        return projectList;
    }

    bool delete_project(int id){
        std::lock_guard<std::mutex> lock(db_mutex);
        
        const char* sql = "DELETE FROM projects WHERE id = ?;";
        sqlite3_stmt* stmt;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;

        sqlite3_bind_int(stmt, 1, id);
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
static std::unordered_map<ConnId, std::shared_ptr<Session>> g_sessions;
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
    std::mutex mtx;
    std::uint64_t serverSeq = 0;
};

static std::unordered_map<std::string, std::shared_ptr<ProjectState>> g_projects;
static std::mutex g_projectsMutex;

static std::shared_ptr<ProjectState> get_project_state(const std::string& projectId) {
    std::lock_guard<std::mutex> lk(g_projectsMutex);
    auto it = g_projects.find(projectId);
    if (it != g_projects.end()) return it->second;

    auto ps = std::make_shared<ProjectState>();

    uint64_t max_seq = g_db->get_max_server_seq(projectId);
    ps->serverSeq = max_seq;

    g_projects[projectId] = ps;

    std::cout << "Restored project " << projectId << " with serverSeq=" << max_seq << "\n";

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
            beast::error_code ec;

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
                json in = json::parse(raw);
                json reqId = in.contains("requestId") ? in["requestId"] : nullptr;

                if (!in.contains("type") || !in["type"].is_string()) {
                    send_to_session(session, make_message(
                        "err.invalid_payload",
                        json{ {"code","ERR_INVALID_PAYLOAD"}, {"message","Missing/invalid type"} },
                        reqId));
                    continue;
                }

                std::string type = in["type"].get<std::string>();
                json payload = in.value("payload", json::object());

                // ---- JOIN PROJECT ----
                if (type == "req.auth.signup"){
                    std::string user =  payload.value("username", "");
                    std::string pass = payload.value("password", "");
                    int userId = g_db->signup_user(user, pass);
                    if (userId > 0) {
                        send_to_session(session, make_message("res.auth.signup_ok", json{{"userId", userId}}, reqId));
                    } else {
                        send_to_session(session, make_message("err.auth", json{{"message","Username already taken"}}, reqId));
                    }
                    continue;
                }
                if (type == "req.auth.login"){
                    std::string user = payload.value("username", "");
                    std::string pass = payload.value("password", "");
                    int userId = g_db->login_user(user, pass);
                    if (userId > 0) {
                        send_to_session(session, make_message("res.auth.login_ok", json{{"userId", userId}}, reqId));
                    } else {
                        send_to_session(session, make_message("err.auth", json{{"message","Information invalide"}}, reqId));
                    }
                    continue;
                }

                if (type == "req.project.create") {
                    std::string name = payload.value("name", "");
                    int projectId = g_db->create_project(name);


                    std::cout << "CREATE name='" << name << "'\n";          ///////////////////////
                    std::cout << "create_project returned: " << projectId << "\n";  ///////////////////////
                    
                    if (projectId > 0) {
                        send_to_session(session, make_message("res.project.create_ok", json{ {"projectId", projectId} }, reqId));
                    }
                    else {
                        send_to_session(session, make_message("err.project", json{ {"message","Problem during creation"} }, reqId));
                    }
                    continue;
                }
                
                if (type == "req.project.list"){
                    std::vector<ProjectMetaData> projectList = g_db->get_project_list();
                    send_to_session(session,make_message("res.project.list_ok", json{ {"projectList",projectList} },reqId));
                    continue;
                }

                if (type == "req.project.delete"){
                    int id = payload.value("projectId",0);
                    int success = g_db->delete_project(id);
                    if (success){
                        send_to_session(session,make_message("res.project.deleted",json{ {"success_state",success} },reqId));
                    }
                    else{
                        send_to_session(session, make_message("err.project", json{ {"message","Problem during deletion"} }, reqId));
                    }
                    continue;
                }

                if (type == "req.project.join") {
                    if (!payload.contains("projectId") || !payload["projectId"].is_number_integer()) {
                        send_to_session(session, make_message("err.invalid_payload",json{ {"code","ERR_INVALID_PAYLOAD"}, {"message","payload.projectId missing"} }, reqId));
                        continue;
                    }

                    int projectIdInt = payload["projectId"].get<int>();
                    std::string projectId = std::to_string(projectIdInt);                                                       //conversion inutile (faut tt changer en int !)

                    send_to_session(session, make_message("res.project.join_ok", json{ {"projectId", projectIdInt} }, reqId));

                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        leave_current_room_locked(session);
                        session->currentProjectId = projectId;
                        g_rooms[projectId].insert(session->id);
                    }

                    // Charge/restore le ProjectState (qui restore serverSeq depuis DB)
                    auto ps = get_project_state(projectId);

                    // Charger l'historique depuis la DB
                    std::vector<json> history = g_db->load_events(projectId);

                    send_to_session(session, make_message(
                        "res.project.joined",
                        json{
                            {"projectId", projectId},
                            {"currentSeq", ps->serverSeq},  // Envoie le bon seq
                            {"eventCount", history.size()}
                        },
                        reqId));

                    // Envoyer l'historique des événements
                    for (const auto& evt : history) {
                        send_to_session(session, evt.dump());
                    }

                    std::string evt = make_message(
                        "evt.presence.join",
                        json{ {"projectId", projectId}, {"connId", session->id} }
                    );
                    broadcast_to_room(projectId, evt, session->id);

                    std::cout << "Client " << session->id << " joined project " << projectId
                        << " (currentSeq=" << ps->serverSeq << ", loaded " << history.size() << " events)\n";
                    continue;
                }

                // ---- PIXEL BRUSH STROKE ----
                if (type == "req.pixel.brush.stroke") {
                    std::string projectId;
                    {
                        std::lock_guard<std::mutex> lk(g_stateMutex);
                        projectId = session->currentProjectId;
                    }

                    if (projectId.empty()) {
                        send_to_session(session, make_message(
                            "err.operation_failed",
                            json{ {"code","ERR_UNAUTHORIZED"}, {"message","Join a project first"} },
                            reqId));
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

                    // Extraire layerId si présent
                    std::string layerId = payload.value("layerId", "default_layer");

                    // Sauvegarder dans SQLite
                    g_db->save_event(projectId, layerId, "pixel.brush.stroke", payload.dump(), seq, timestamp);

                    // Broadcast l'événement
                    std::string evt = make_message(
                        "evt.pixel.stroke.applied",
                        json{
                            {"projectId", projectId},
                            {"serverSeq", seq},
                            {"fromConnId", session->id},
                            {"stroke", payload}
                        }
                    );
                    broadcast_to_room(projectId, evt, session->id);

                    send_to_session(session, make_message(
                        "res.pixel.stroke.accepted",
                        json{ {"ok", true}, {"serverSeq", seq} },
                        reqId));

                    std::cout << "Saved stroke event (seq=" << seq << ") for project " << projectId << "\n";
                    continue;
                }

                // Unknown type
                send_to_session(session, make_message(
                    "res.ping",
                    json{ {"ok", true}, {"note","unknown type"} },
                    reqId));

            }
            catch (const std::exception& e) {
                send_to_session(session, make_message(
                    "err.invalid_payload",
                    json{ {"code","ERR_INVALID_PAYLOAD"}, {"message","Invalid JSON"}, {"details", e.what()} }
                ));
            }
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Session exception (connId=" << session->id << "): " << e.what() << "\n";
    }

    // Cleanup
    std::string leftProject;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        leftProject = session->currentProjectId;
        leave_current_room_locked(session);
        g_sessions.erase(session->id);
    }

    if (!leftProject.empty()) {
        std::string evt = make_message(
            "evt.presence.leave",
            json{ {"projectId", leftProject}, {"connId", session->id}, {"reason","disconnect"} }
        );
        broadcast_to_room(leftProject, evt, session->id);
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

        // Compter les événements par projet
        std::lock_guard<std::mutex> lk(g_projectsMutex);
        for (const auto& [projectId, ps] : g_projects) {
            int count = g_db->count_events(projectId);
            std::cout << " Autosave: project " << projectId
                << " has " << count << " events (currentSeq=" << ps->serverSeq << ")\n";
        }
    }
    std::cout << "Autosave thread stopped\n";
}

// ============================================================================
// MAIN
// ============================================================================

int main() {
    try {
        // Initialize database
        g_db = std::make_unique<DatabaseManager>("project_data.db");

        // Start autosave thread
        std::thread autosave_worker(autosave_thread);

        asio::io_context ioc;

        tcp::endpoint ep{ tcp::v4(), 9002 };
        tcp::acceptor acceptor{ ioc };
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

            auto session = std::make_shared<Session>(std::move(socket));
            session->id = nextConnId++;

            {
                std::lock_guard<std::mutex> lk(g_stateMutex);
                g_sessions[session->id] = session;
            }

            std::thread(session_thread, session).detach();
        }

        g_autosave_running = false;
        autosave_worker.join();

    }
    catch (const std::exception& e) {
        std::cerr << " Fatal server error: " << e.what() << "\n";
        return 1;
    }
}
