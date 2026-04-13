#include "session_manager.h"
#include "server_context.h"
#include "database_manager.h"

// Broadcast un message a une seule session actuelle du client (different de send_to_user)
void send_to_session(const std::shared_ptr<Session>& s, const std::string& msg) {
    if (!s) return;
    std::lock_guard<std::mutex> lk(s->writeMutex);
    beast::error_code ec;
    s->wss.text(true);
    s->wss.write(asio::buffer(msg), ec);
}





/* Broadcast un message aux clients connectés dans un room (projet en mode dessin) */
void broadcast_to_room(const std::string& projectId, const std::string& msg, ConnId exceptId) {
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
void broadcast_to_all(const std::string& msg, ConnId exceptId) {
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
void broadcast_to_project_members(int projectId, const std::string& msg, ConnId exceptId){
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
void send_to_user(int userId, const std::string& msg, ConnId exceptId){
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

void leave_current_room_locked(const std::shared_ptr<Session>& session) {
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
void evict_project_room_locked(const std::string& projectId) {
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
