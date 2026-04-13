#pragma once
#include "ws_server.h"

class DatabaseManager;
struct Session;
struct ProjectState;

extern std::unique_ptr<DatabaseManager> g_db;

extern std::unordered_map<std::string, std::unordered_set<ConnId>> g_rooms;
extern std::unordered_map<ConnId, std::shared_ptr<Session>> g_sessions;
extern std::mutex g_stateMutex;

extern std::unordered_map<std::string, std::shared_ptr<ProjectState>> g_projects;
extern std::mutex g_projectsMutex;
