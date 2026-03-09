#include <boost/asio/connect.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/websocket.hpp>
#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>

namespace asio  = boost::asio;
namespace beast = boost::beast;
namespace ws    = beast::websocket;
using tcp       = asio::ip::tcp;
using json      = nlohmann::json;

#define REQUIRE(cond, msg) \
    do { if (!(cond)) { std::cerr << "[FAIL] " << msg << "\n"; return 2; } } while (0)

static json recv_json(ws::stream<tcp::socket>& sock) {
    beast::flat_buffer buffer;
    sock.read(buffer);
    auto s = beast::buffers_to_string(buffer.data());
    return json::parse(s);
}

static json send_request(ws::stream<tcp::socket>& sock, int reqId, const std::string& type, const json& payload) {
    json req;
    req["type"] = type;
    req["requestId"] = reqId;
    req["payload"] = payload;

    auto msg = req.dump();
    sock.write(asio::buffer(msg));

    // Le serveur renvoie requestId => on attend la réponse qui match
    for (;;) {
        json resp = recv_json(sock);
        if (resp.contains("requestId") && resp["requestId"] == reqId) return resp;
        // sinon: ignore (au cas où)
    }
}

static std::string unique_suffix() {
    auto now = static_cast<unsigned long long>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count()
    );

    // suffixe court, alphanumérique, pour rester sous la limite de 15 caractères
    return std::to_string(now % 1000000ULL) + std::to_string(std::rand() % 1000);
}

int main() {
    std::srand((unsigned)std::time(nullptr));

    const std::string host = "127.0.0.1";
    const std::string port = "9002";

    asio::io_context ioc;
    tcp::resolver resolver{ioc};
    auto const results = resolver.resolve(host, port);

    tcp::socket socket{ioc};
    asio::connect(socket, results.begin(), results.end());

    ws::stream<tcp::socket> sock{std::move(socket)};
    sock.handshake(host + ":" + port, "/");

    int reqId = 1;
    const std::string user = "u_" + unique_suffix();
    const std::string pass = "pass_" + unique_suffix(); // >= 4 chars

    // SIGNUP (ok ou username déjà pris -> accepté)
    {
        auto resp = send_request(sock, reqId++, "req.auth.signup",
                                 json{{"username", user}, {"password", pass}});
        auto type = resp.value("type", "");
        REQUIRE(type == "res.auth.signup_ok", "signup: expected res.auth.signup_ok, got: " + resp.dump());
    }

    // LOGIN (doit ok)
    {
        auto resp = send_request(sock, reqId++, "req.auth.login",
                                 json{{"username", user}, {"password", pass}});
        REQUIRE(resp.value("type", "") == "res.auth.login_ok", "login: expected res.auth.login_ok");
    }

    int projectId = -1;

    // CREATE PROJECT
    {
        std::string pname = "proj_" + unique_suffix();
        auto resp = send_request(sock, reqId++, "req.project.create", json{{"name", pname}});
        REQUIRE(resp.value("type", "") == "res.project.create_ok", "create: expected res.project.create_ok");
        projectId = resp["payload"].value("projectId", -1);
        REQUIRE(projectId > 0, "create: invalid projectId");
    }

    // LIST PROJECTS -> doit contenir projectId
    {
        auto resp = send_request(sock, reqId++, "req.project.list", json::object());
        REQUIRE(resp.value("type", "") == "res.project.list_ok", "list: expected res.project.list_ok");
        auto arr = resp["payload"].value("projectList", json::array());
        bool found = false;
        for (auto& p : arr) {
            if (p.value("id", -1) == projectId) { found = true; break; }
        }
        REQUIRE(found, "list: created projectId not found");
    }

    // DELETE PROJECT
    {
        auto resp = send_request(sock, reqId++, "req.project.delete", json{{"projectId", projectId}});
        REQUIRE(resp.value("type", "") == "res.project.deleted", "delete: expected res.project.deleted");
        REQUIRE(resp["payload"].value("success_state", false) == true, "delete: success_state != true");
    }

    // LIST PROJECTS -> ne doit plus contenir projectId
    {
        auto resp = send_request(sock, reqId++, "req.project.list", json::object());
        REQUIRE(resp.value("type", "") == "res.project.list_ok", "list2: expected res.project.list_ok");
        auto arr = resp["payload"].value("projectList", json::array());
        bool found = false;
        for (auto& p : arr) {
            if (p.value("id", -1) == projectId) { found = true; break; }
        }
        REQUIRE(!found, "list2: deleted projectId still present");
    }

    sock.close(ws::close_code::normal);
    std::cout << "[OK] ws_protocol_tests passed\n";
    return 0;
}