#pragma once
#include "ws_server.h"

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

void send_to_session(const std::shared_ptr<Session>& s, const std::string& msg);
void broadcast_to_room(const std::string& projectId, const std::string& msg, ConnId exceptId = 0);
void broadcast_to_all(const std::string& msg, ConnId exceptId = 0);
void broadcast_to_project_members(int projectId, const std::string& msg, ConnId exceptId = 0);
void send_to_user(int userId, const std::string& msg, ConnId exceptId = 0);
void leave_current_room_locked(const std::shared_ptr<Session>& session);
void evict_project_room_locked(const std::string& projectId);
