#pragma once

#include <iostream>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <numeric>
#include <ctime>

#include <thread>
#include <mutex>
#include <atomic>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <memory>
#include <string>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>

#include <sqlite3.h>
#include <nlohmann/json.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/websocket.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/random/random_device.hpp>
#include <boost/random/uniform_int_distribution.hpp>

namespace asio = boost::asio;
namespace beast = boost::beast;
namespace ws = beast::websocket;
using tcp = asio::ip::tcp;
using json = nlohmann::json;
using ConnId = std::uint64_t;

struct ProjectMetaData {
    int id = -1;
    std::string name;
    std::string role;
    int mapWidthPx = 1500;
    int mapHeightPx = 1500;
    int scaleMeters = 1;
    int scalePixels = 1;
    double metersPerPixel = 1.0;
};

struct ChatMessage {
    int userId = -1;
    std::string username;
    std::string content;
    std::string time;
};

struct ProjectMemberInfo {
    int userId = -1;
    std::string username;
    std::string role;
};

inline void to_json(nlohmann::json& j, const ProjectMetaData& p) {
    j = nlohmann::json{
        {"id", p.id},
        {"name", p.name},
        {"role", p.role},
        {"mapWidthPx", p.mapWidthPx},
        {"mapHeightPx", p.mapHeightPx},
        {"scaleMeters", p.scaleMeters},
        {"scalePixels", p.scalePixels},
        {"metersPerPixel", p.metersPerPixel}
    };
}

inline void to_json(nlohmann::json& j, const ChatMessage& c) {
    j = nlohmann::json{
        {"userId", c.userId},
        {"username",c.username},
        {"content", c.content},
        {"time", c.time}
    };
}

inline void to_json(nlohmann::json& j, const ProjectMemberInfo& m) {
    j = nlohmann::json{
        {"userId", m.userId},
        {"username", m.username},
        {"role", m.role}
    };
}
