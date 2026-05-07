#pragma once
#include "ws_server.h"
#include "session_manager.h"

struct ProjectState {
    std::mutex    mtx;

    // Empêche deux Ctrl+Z simultanés sur le même projet.
    // Sans ce verrou, deux clients pourraient annuler la même transaction en même temps.
    std::mutex    undoMtx;

    std::uint64_t serverSeq = 0;
};

extern std::atomic<bool> g_autosave_running;

std::shared_ptr<ProjectState> get_project_state(const std::string& projectId);
std::string payload_string_value(const json& payload, const char* key);
std::string infer_layer_id_from_payload(const json& payload);
std::string broadcast_type_for_event(const std::string& eventType);
json build_broadcast_payload_for_event(const std::string& projectId,
                                       const std::string& eventType,
                                       const json& payload,
                                       std::uint64_t seq,
                                       const std::shared_ptr<Session>& session);
bool save_and_broadcast_event(const std::string& projectId,
                              const std::string& eventType,
                              const json& payload,
                              const std::shared_ptr<Session>& session,
                              ConnId exceptId,
                              std::uint64_t* outSeq = nullptr);
std::string make_undo_txn_id(ConnId connId);
void autosave_thread();
