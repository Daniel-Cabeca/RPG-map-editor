#pragma once
#include "ws_server.h"
#include "session_manager.h"

bool handle_chat_request(const std::shared_ptr<Session>& session,
                           const std::string& type,
                           const json& payload,
                           const json& reqId);

void publish_chat_notification(int projectId,
                               const std::string& message,
                               ConnId exceptId = 0);
