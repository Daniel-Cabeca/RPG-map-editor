#include "database_manager.h"

#include <sqlite3.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <utility>


namespace {

struct EventUndoMetadata {
    std::string txnId;
    bool generatedByUndo = false;
    std::string undoOfTxnId;
    bool hasUndo = false;
};

// Lit une valeur de payload qui peut être stockée en string ou en nombre.
// On garde ce helper local pour ne pas dépendre du code de ProjectState dans la DB.
std::string json_string_value(const json& payload, const char* key) {
    if (!payload.is_object() || !payload.contains(key)) return {};
    const json& value = payload.at(key);
    if (value.is_string()) return value.get<std::string>();
    if (value.is_number_integer()) return std::to_string(value.get<long long>());
    if (value.is_number_unsigned()) return std::to_string(value.get<unsigned long long>());
    return {};
}

// Extrait les métadonnées de Ctrl+Z depuis le JSON de l'événement.
// Ces champs restent dans le payload comme avant, mais ils sont aussi copiés
// dans des colonnes SQLite pour éviter de reparcourir tout l'historique.
EventUndoMetadata extract_event_undo_metadata(const std::string& payload_json) {
    EventUndoMetadata meta;

    try {
        const json payload = json::parse(payload_json);
        if (!payload.is_object()) {
            return meta;
        }

        meta.txnId = json_string_value(payload, "_txnId");
        meta.undoOfTxnId = json_string_value(payload, "_undoOfTxnId");
        meta.generatedByUndo = payload.value("_generatedByUndo", false);
        meta.hasUndo = payload.contains("_undo") && payload["_undo"].is_array() && !payload["_undo"].empty();
    } catch (const std::exception& e) {
        std::cerr << "[DB] Failed to parse event undo metadata: " << e.what() << "\n";
    }

    return meta;
}

} // namespace

bool DatabaseManager::exec_sql(const char* sql) {
        char* err_msg = nullptr;
        int rc = sqlite3_exec(db, sql, nullptr, nullptr, &err_msg);
        if (rc != SQLITE_OK) {
            std::cerr << "SQL error: " << err_msg << "\n";
            sqlite3_free(err_msg);
            return false;
        }
        return true;
    }

bool DatabaseManager::column_exists_unlocked(const char* table, const char* column) {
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

DatabaseManager::DatabaseManager(const std::string& db_path) {
        int rc = sqlite3_open(db_path.c_str(), &db);
        if (rc != SQLITE_OK) {
            std::cerr << "Cannot open database: " << sqlite3_errmsg(db) << "\n";
            db = nullptr;
            return;
        }
        std::cout << "SQLite database opened: " << db_path << "\n";
        init_tables();
    }

DatabaseManager::~DatabaseManager() {
        if (db) {
            sqlite3_close(db);
            std::cout << "SQLite database closed.\n";
        }
    }

void DatabaseManager::init_tables() {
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
            " timestamp TEXT NOT NULL,"
            " txn_id TEXT,"
            " generated_by_undo INTEGER NOT NULL DEFAULT 0,"
            " undo_of_txn_id TEXT,"
            " has_undo INTEGER NOT NULL DEFAULT 0,"
            " undo_metadata_ready INTEGER NOT NULL DEFAULT 0"
            ");"
        );
        // Migration douce pour les anciennes bases déjà créées avant l'optimisation du Ctrl+Z.
        // Ces colonnes évitent de devoir parser tout le JSON de tout le projet à chaque undo.
        if (!column_exists_unlocked("events", "txn_id")) {
            exec_sql("ALTER TABLE events ADD COLUMN txn_id TEXT;");
        }
        if (!column_exists_unlocked("events", "generated_by_undo")) {
            exec_sql("ALTER TABLE events ADD COLUMN generated_by_undo INTEGER NOT NULL DEFAULT 0;");
        }
        if (!column_exists_unlocked("events", "undo_of_txn_id")) {
            exec_sql("ALTER TABLE events ADD COLUMN undo_of_txn_id TEXT;");
        }
        if (!column_exists_unlocked("events", "has_undo")) {
            exec_sql("ALTER TABLE events ADD COLUMN has_undo INTEGER NOT NULL DEFAULT 0;");
        }
        if (!column_exists_unlocked("events", "undo_metadata_ready")) {
            exec_sql("ALTER TABLE events ADD COLUMN undo_metadata_ready INTEGER NOT NULL DEFAULT 0;");
        }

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
        exec_sql("CREATE INDEX IF NOT EXISTS idx_events_project_txn_seq ON events(project_id, txn_id, server_seq);");
        exec_sql("CREATE INDEX IF NOT EXISTS idx_events_project_undo_lookup ON events(project_id, generated_by_undo, has_undo, server_seq);");
        exec_sql("CREATE INDEX IF NOT EXISTS idx_events_project_undo_of_txn ON events(project_id, generated_by_undo, undo_of_txn_id);");
        exec_sql("CREATE INDEX IF NOT EXISTS idx_events_undo_metadata_ready ON events(undo_metadata_ready);");

        backfill_event_undo_metadata_unlocked();

        std::cout << " Tables initialized.\n";
    }

void DatabaseManager::backfill_event_undo_metadata_unlocked() {
        if (!db) return;

        const char* selectSql =
            "SELECT id, payload FROM events WHERE undo_metadata_ready = 0;";

        sqlite3_stmt* selectStmt = nullptr;
        if (sqlite3_prepare_v2(db, selectSql, -1, &selectStmt, nullptr) != SQLITE_OK) {
            std::cerr << "[DB] Failed to prepare undo metadata backfill SELECT: " << sqlite3_errmsg(db) << "\n";
            return;
        }

        std::vector<std::pair<sqlite3_int64, std::string>> rowsToBackfill;
        while (sqlite3_step(selectStmt) == SQLITE_ROW) {
            const sqlite3_int64 eventId = sqlite3_column_int64(selectStmt, 0);
            const unsigned char* payloadText = sqlite3_column_text(selectStmt, 1);
            rowsToBackfill.emplace_back(eventId, payloadText ? reinterpret_cast<const char*>(payloadText) : "");
        }
        sqlite3_finalize(selectStmt);

        if (rowsToBackfill.empty()) {
            return;
        }

        std::cout << "[DB] Backfilling undo metadata for " << rowsToBackfill.size() << " events...\n";

        exec_sql("BEGIN TRANSACTION;");

        const char* updateSql =
            "UPDATE events "
            "SET txn_id = ?, generated_by_undo = ?, undo_of_txn_id = ?, has_undo = ?, undo_metadata_ready = 1 "
            "WHERE id = ?;";

        sqlite3_stmt* updateStmt = nullptr;
        if (sqlite3_prepare_v2(db, updateSql, -1, &updateStmt, nullptr) != SQLITE_OK) {
            std::cerr << "[DB] Failed to prepare undo metadata backfill UPDATE: " << sqlite3_errmsg(db) << "\n";
            exec_sql("ROLLBACK;");
            return;
        }

        for (const auto& [eventId, payloadJson] : rowsToBackfill) {
            const EventUndoMetadata meta = extract_event_undo_metadata(payloadJson);

            sqlite3_reset(updateStmt);
            sqlite3_clear_bindings(updateStmt);
            sqlite3_bind_text (updateStmt, 1, meta.txnId.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int  (updateStmt, 2, meta.generatedByUndo ? 1 : 0);
            sqlite3_bind_text (updateStmt, 3, meta.undoOfTxnId.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int  (updateStmt, 4, meta.hasUndo ? 1 : 0);
            sqlite3_bind_int64(updateStmt, 5, eventId);

            if (sqlite3_step(updateStmt) != SQLITE_DONE) {
                std::cerr << "[DB] Failed to update undo metadata: " << sqlite3_errmsg(db) << "\n";
            }
        }

        sqlite3_finalize(updateStmt);
        exec_sql("COMMIT;");
        std::cout << "[DB] Undo metadata backfill finished.\n";
    }

void DatabaseManager::save_event(const std::string& project_id,
                    const std::string& layer_id,
                    const std::string& event_type,
                    const std::string& payload_json,
                    uint64_t server_seq,
                    const std::string& timestamp) {
        std::lock_guard<std::mutex> lock(db_mutex);
        if (!db) return;

        // On garde le payload complet comme avant pour le replay du projet,
        // mais on extrait aussi les champs utiles au Ctrl+Z dans des colonnes indexées.
        const EventUndoMetadata undoMeta = extract_event_undo_metadata(payload_json);

        const char* sql =
            "INSERT INTO events (project_id, layer_id, event_type, payload, server_seq, timestamp, "
            "txn_id, generated_by_undo, undo_of_txn_id, has_undo, undo_metadata_ready) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 1);";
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
        sqlite3_bind_text (stmt, 7, undoMeta.txnId.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int  (stmt, 8, undoMeta.generatedByUndo ? 1 : 0);
        sqlite3_bind_text (stmt, 9, undoMeta.undoOfTxnId.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int  (stmt, 10, undoMeta.hasUndo ? 1 : 0);

        if (sqlite3_step(stmt) != SQLITE_DONE)
            std::cerr << "Failed to insert event: " << sqlite3_errmsg(db) << "\n";

        sqlite3_finalize(stmt);
    }

std::vector<json> DatabaseManager::load_events(const std::string& project_id, uint64_t after_seq) {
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

std::string DatabaseManager::find_last_undoable_txn(const std::string& project_id) {
        std::lock_guard<std::mutex> lock(db_mutex);
        if (!db) return "";

        // On cherche directement la dernière transaction qui contient un _undo exploitable
        // et qui n'a pas déjà été annulée par une transaction générée par Ctrl+Z.
        const char* sql =
            "SELECT e.txn_id "
            "FROM events e "
            "WHERE e.project_id = ? "
            "  AND e.generated_by_undo = 0 "
            "  AND e.has_undo = 1 "
            "  AND e.txn_id IS NOT NULL "
            "  AND e.txn_id <> '' "
            "  AND NOT EXISTS ("
            "      SELECT 1 "
            "      FROM events u "
            "      WHERE u.project_id = e.project_id "
            "        AND u.generated_by_undo = 1 "
            "        AND u.undo_of_txn_id = e.txn_id"
            "  ) "
            "ORDER BY e.server_seq DESC "
            "LIMIT 1;";

        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            std::cerr << "[DB] Failed to prepare undo transaction query: " << sqlite3_errmsg(db) << "\n";
            return "";
        }

        sqlite3_bind_text(stmt, 1, project_id.c_str(), -1, SQLITE_TRANSIENT);

        std::string txnId;
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            const unsigned char* text = sqlite3_column_text(stmt, 0);
            if (text) txnId = reinterpret_cast<const char*>(text);
        }

        sqlite3_finalize(stmt);
        return txnId;
    }

std::vector<json> DatabaseManager::load_events_for_txn(const std::string& project_id, const std::string& txn_id) {
        std::lock_guard<std::mutex> lock(db_mutex);
        std::vector<json> events;
        if (!db || project_id.empty() || txn_id.empty()) return events;

        const char* sql =
            "SELECT event_type, payload, server_seq, timestamp FROM events "
            "WHERE project_id = ? "
            "  AND txn_id = ? "
            "  AND generated_by_undo = 0 "
            "ORDER BY server_seq ASC;";

        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            std::cerr << "[DB] Failed to prepare transaction event SELECT: " << sqlite3_errmsg(db) << "\n";
            return events;
        }

        sqlite3_bind_text(stmt, 1, project_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, txn_id.c_str(), -1, SQLITE_TRANSIENT);

        while (sqlite3_step(stmt) == SQLITE_ROW) {
            try {
                json evt;
                evt["type"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
                std::string ps = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
                evt["payload"] = json::parse(ps);
                evt["serverSeq"] = sqlite3_column_int64(stmt, 2);
                evt["timestamp"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
                events.push_back(evt);
            } catch (const std::exception& e) {
                std::cerr << "[DB] Failed to parse transaction event payload: " << e.what() << "\n";
            }
        }

        sqlite3_finalize(stmt);
        return events;
    }

int DatabaseManager::count_events(const std::string& project_id) {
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

uint64_t DatabaseManager::get_max_server_seq(const std::string& project_id) {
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
int DatabaseManager::signup_user(const std::string& username, const std::string& password) {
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
int DatabaseManager::login_user(const std::string& username, const std::string& password) {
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
int DatabaseManager::create_project(const std::string& name, int creatorId, int mapWidthPx, int mapHeightPx, int scaleMeters, int scalePixels, double metersPerPixel) {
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

int DatabaseManager::duplicate_project(int sourceProjectId, int newOwnerUserId) {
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

        // 4) Copier l'historique/events.
        // On copie aussi les colonnes techniques du Ctrl+Z pour que le projet dupliqué
        // garde un historique cohérent et un undo rapide dès son ouverture.
        const char* sqlCopyEvents =
            "INSERT INTO events(project_id, layer_id, event_type, payload, server_seq, timestamp, "
            "txn_id, generated_by_undo, undo_of_txn_id, has_undo, undo_metadata_ready) "
            "SELECT ?, layer_id, event_type, payload, server_seq, timestamp, "
            "txn_id, generated_by_undo, undo_of_txn_id, has_undo, undo_metadata_ready "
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

std::vector<ProjectMetaData> DatabaseManager::get_project_list() {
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

bool DatabaseManager::delete_project(int id) {
        std::lock_guard<std::mutex> lock(db_mutex);
        const char* sql = "DELETE FROM projects WHERE id = ?;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;
        sqlite3_bind_int(stmt, 1, id);
        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return (rc == SQLITE_DONE);
    }

bool DatabaseManager::rename_project(int id, const std::string& new_name) {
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

std::string DatabaseManager::get_user_role_in_project(int projectId, int userId) {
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

ProjectMetaData DatabaseManager::get_project_metadata(int projectId) {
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

bool DatabaseManager::user_has_access_to_project(int projectId, int userId) {
        return !get_user_role_in_project(projectId, userId).empty();
    }

bool DatabaseManager::verif_role(int userId,int projectId,const std::string& new_role){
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

std::string DatabaseManager::generate_code(){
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

std::string DatabaseManager::add_code(int projectId,const std::string& new_role){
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

int DatabaseManager::check_used_code(const std::string& code){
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

bool DatabaseManager::valid_user(int userId,int projectId){
        std::lock_guard<std::mutex> lock(db_mutex);
        if (!db) return false;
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

bool DatabaseManager::add_project_member(int userId,const std::string& code){ //with code get role and projectId, then add userId,projId,and role to project_members table
        std::lock_guard<std::mutex> lock(db_mutex);
        const unsigned char* role = nullptr;
        int projectId = -1;

        if (!db) return false;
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
            return false;
        }

        role = sqlite3_column_text(stmt1,0);
        projectId = sqlite3_column_int(stmt1,1);
        if (!role) {
            sqlite3_finalize(stmt1);
            exec_sql("ROLLBACK;");
            return false;
        }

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

std::vector<ProjectMetaData> DatabaseManager::get_project_list_for_user(int userId) {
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

std::vector<ProjectMemberInfo> DatabaseManager::get_project_members(int projectId) {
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

bool DatabaseManager::update_project_member_role(int projectId, int targetUserId, const std::string& newRole) {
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

bool DatabaseManager::remove_project_member(int projectId, int targetUserId) {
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

int DatabaseManager::count_project_owners(int projectId) {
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

bool DatabaseManager::transfer_project_ownership(int projectId, int oldOwnerUserId, int newOwnerUserId) {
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

bool DatabaseManager::add_message(int userId, int projectId, const std::string& textmessage, const std::string& time){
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

bool DatabaseManager::add_system_message(int projectId, const std::string& textmessage, const std::string& time){
        std::lock_guard<std::mutex> lock(db_mutex);
        if (!db) return false;

        const char* sql = "INSERT INTO chat_message(user_id, project_id, message, time) VALUES (NULL, ?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;

        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;

        sqlite3_bind_int(stmt, 1, projectId);
        sqlite3_bind_text(stmt, 2, textmessage.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, time.c_str(), -1, SQLITE_TRANSIENT);

        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return (rc == SQLITE_DONE);
    }

std::vector<ChatMessage> DatabaseManager::show_messages(int projectId){
        std::lock_guard<std::mutex> lock(db_mutex);
        std::vector<ChatMessage> chatMessage;
        if (!db) return chatMessage;

        const char* sql = 
            "SELECT cm.user_id, u.username, cm.message, cm.time "
            "FROM chat_message cm "
            "LEFT JOIN users u ON cm.user_id = u.id "
            "WHERE cm.project_id = ? "
            "ORDER BY cm.rowid ASC;";  // Chronological order

        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) return chatMessage;

        sqlite3_bind_int(stmt, 1, projectId);

        while (sqlite3_step(stmt) == SQLITE_ROW) {
            ChatMessage message;

            if (sqlite3_column_type(stmt, 0) == SQLITE_NULL) {
                message.userId = -1;
                message.isNotification = true;
            } else {
                message.userId = sqlite3_column_int(stmt, 0);
                message.isNotification = false;
            }

            const unsigned char* textUser = sqlite3_column_text(stmt, 1);
            if (textUser) message.username = reinterpret_cast<const char*>(textUser);

            const unsigned char* textContent = sqlite3_column_text(stmt,2);
            if(textContent) message.content = reinterpret_cast<const char*>(textContent);

            const unsigned char* textTime = sqlite3_column_text(stmt,3);
            if(textTime) message.time = reinterpret_cast<const char*>(textTime);

            chatMessage.push_back(message);
        }
        sqlite3_finalize(stmt);
        return chatMessage;
    }

std::string DatabaseManager::get_username(int userId){
    std::lock_guard<std::mutex> lock(db_mutex);
    const char* sql = "SELECT username FROM users WHERE id = ?;";
    sqlite3_stmt* stmt = nullptr;
    std::string name = "";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, userId);
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        }
    }
    sqlite3_finalize(stmt);
    return name;
}
