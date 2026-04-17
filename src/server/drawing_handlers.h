#pragma once
#include "ws_server.h"
#include "session_manager.h"

bool handle_drawing_request(const std::shared_ptr<Session>& session,
                           const std::string& type,
                           const json& payload,
                           const json& reqId);
