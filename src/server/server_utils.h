#pragma once
#include "ws_server.h"

std::string current_timestamp_iso8601();
std::string make_message(const char* type, const json& payload, const json& requestId = nullptr);
std::string hash_password(const std::string& password);
bool validate_username(const std::string& username);
bool validate_password(const std::string& password);
bool is_valid_project_role(const std::string& role);
bool can_edit_project_content(const std::string& role);
bool can_manage_permissions(const std::string& role);
