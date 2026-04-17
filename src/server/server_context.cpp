#include "server_context.h"
#include "database_manager.h"
#include "session_manager.h"
#include "project_state.h"

std::unique_ptr<DatabaseManager> g_db;

std::unordered_map<std::string, std::unordered_set<ConnId>> g_rooms;
std::unordered_map<ConnId, std::shared_ptr<Session>> g_sessions;
std::mutex g_stateMutex;

std::unordered_map<std::string, std::shared_ptr<ProjectState>> g_projects;
std::mutex g_projectsMutex;
