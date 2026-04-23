#pragma once
#include "ws_server.h"
#include "session_manager.h"

bool handle_drawing_request(const std::shared_ptr<Session>& session,
                           const std::string& type,
                           const json& payload,
                           const json& reqId);


//helper pour verif_role si spectateur
bool can_edit_project_content(std::shared_ptr<Session> session, const std::string& projectId, const json& reqId);