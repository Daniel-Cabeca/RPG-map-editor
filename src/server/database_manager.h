#pragma once

#include "ws_server.h"
#include "server_utils.h"

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

struct sqlite3;

class DatabaseManager {
private:
    sqlite3* db = nullptr;
    std::mutex db_mutex;
    bool exec_sql(const char* sql);

    bool column_exists_unlocked(const char* table, const char* column);

    // Remplit les colonnes techniques utilisées par le Ctrl+Z optimisé.
    // Cette migration est appelée au démarrage pour les anciennes bases.
    void backfill_event_undo_metadata_unlocked();

public:
    DatabaseManager(const std::string& db_path);

    ~DatabaseManager();

    void init_tables();

    void save_event(const std::string& project_id,
                        const std::string& layer_id,
                        const std::string& event_type,
                        const std::string& payload_json,
                        uint64_t server_seq,
                        const std::string& timestamp);

    std::vector<json> load_events(const std::string& project_id, uint64_t after_seq = 0);

    // Recherche directement la dernière transaction annulable sans relire tout l'historique.
    std::string find_last_undoable_txn(const std::string& project_id);

    // Charge uniquement les événements liés à une transaction donnée.
    std::vector<json> load_events_for_txn(const std::string& project_id, const std::string& txn_id);

    int count_events(const std::string& project_id);

    uint64_t get_max_server_seq(const std::string& project_id);

// Retourne id > 0 si ok, -2 si username déjà pris, -1 si erreur interne
    int signup_user(const std::string& username, const std::string& password);

// Retourne id > 0 si ok, -1 si identifiants incorrects
    int login_user(const std::string& username, const std::string& password);

// Retourne l'Id du projet > 0 si réussi
    int create_project(const std::string& name, int creatorId, int mapWidthPx, int mapHeightPx, int scaleMeters, int scalePixels, double metersPerPixel);

    int duplicate_project(int sourceProjectId, int newOwnerUserId);

    std::vector<ProjectMetaData> get_project_list();

    bool delete_project(int id);

    bool rename_project(int id, const std::string& new_name);

    std::string get_user_role_in_project(int projectId, int userId);

    ProjectMetaData get_project_metadata(int projectId);

    bool user_has_access_to_project(int projectId, int userId);

    bool verif_role(int userId,int projectId,const std::string& new_role);

    std::string generate_code();

    std::string add_code(int projectId,const std::string& new_role);

    int check_used_code(const std::string& code);

    bool valid_user(int userId,int projectId);

    bool add_project_member(int userId,const std::string& code);

    std::vector<ProjectMetaData> get_project_list_for_user(int userId);

    std::vector<ProjectMemberInfo> get_project_members(int projectId);

    bool update_project_member_role(int projectId, int targetUserId, const std::string& newRole);

    bool remove_project_member(int projectId, int targetUserId);

    int count_project_owners(int projectId);

    bool transfer_project_ownership(int projectId, int oldOwnerUserId, int newOwnerUserId);

// Chat message methods

    bool add_message(int userId, int projectId, const std::string& textmessage, const std::string& time);

    bool add_system_message(int projectId, const std::string& textmessage, const std::string& time);

    std::vector<ChatMessage> show_messages(int projectId);
    std::string get_username(int userId);
};