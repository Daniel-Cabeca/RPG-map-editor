#include <gtest/gtest.h>

#include <boost/asio/connect.hpp>
#include <algorithm>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/websocket.hpp>
#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>
#include <thread>

#ifdef __unix__
#include <fcntl.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace asio  = boost::asio;
namespace beast = boost::beast;
namespace ws    = beast::websocket;
using tcp       = asio::ip::tcp;
using json      = nlohmann::json;
namespace fs    = std::filesystem;

namespace {

constexpr auto kHost = "127.0.0.1";
constexpr auto kPort = "9002";

std::string unique_suffix() {
    const auto now = static_cast<unsigned long long>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count());
    std::mt19937 rng(static_cast<unsigned int>(now));
    std::uniform_int_distribution<int> dist(100, 999);
    return std::to_string(now % 1000000ULL) + std::to_string(dist(rng));
}

json recv_json(ws::stream<tcp::socket>& sock) {
    beast::flat_buffer buffer;
    sock.read(buffer);
    return json::parse(beast::buffers_to_string(buffer.data()));
}

json send_request(ws::stream<tcp::socket>& sock, int request_id, const std::string& type, const json& payload) {
    json req{
        {"type", type},
        {"requestId", request_id},
        {"payload", payload}
    };

    const auto msg = req.dump();
    sock.write(asio::buffer(msg));

    for (;;) {
        json resp = recv_json(sock);
        if (resp.contains("requestId") && resp["requestId"] == request_id) {
            return resp;
        }
    }
}

#ifdef __unix__
class ServerProcess {
public:
    ServerProcess(std::string binary_path, fs::path runtime_dir)
        : binary_path_(std::move(binary_path)), runtime_dir_(std::move(runtime_dir)) {}

    void start() {
        if (binary_path_.empty()) {
            throw std::runtime_error("WS_SERVER_BINARY is empty");
        }

        fs::remove_all(runtime_dir_);
        fs::create_directories(runtime_dir_);

        pid_ = fork();
        if (pid_ < 0) {
            throw std::runtime_error("fork() failed");
        }

        if (pid_ == 0) {
            const auto log_path = runtime_dir_ / "server.log";
            const int fd = ::open(log_path.c_str(), O_CREAT | O_WRONLY | O_TRUNC, 0644);
            if (fd >= 0) {
                ::dup2(fd, STDOUT_FILENO);
                ::dup2(fd, STDERR_FILENO);
                ::close(fd);
            }

            if (::chdir(runtime_dir_.c_str()) != 0) {
                _exit(126);
            }

            ::execl(binary_path_.c_str(), binary_path_.c_str(), static_cast<char*>(nullptr));
            _exit(127);
        }

        wait_until_ready();
    }

    ~ServerProcess() {
        stop();
    }

    void stop() {
        if (pid_ <= 0) {
            return;
        }

        ::kill(pid_, SIGTERM);
        for (int i = 0; i < 50; ++i) {
            int status = 0;
            const pid_t result = ::waitpid(pid_, &status, WNOHANG);
            if (result == pid_) {
                pid_ = -1;
                return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        ::kill(pid_, SIGKILL);
        ::waitpid(pid_, nullptr, 0);
        pid_ = -1;
    }

private:
    void wait_until_ready() {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (std::chrono::steady_clock::now() < deadline) {
            int status = 0;
            const pid_t result = ::waitpid(pid_, &status, WNOHANG);
            if (result == pid_) {
                throw std::runtime_error("ws_server exited before becoming ready");
            }

            try {
                asio::io_context ioc;
                tcp::resolver resolver{ioc};
                auto endpoints = resolver.resolve(kHost, kPort);
                tcp::socket socket{ioc};
                asio::connect(socket, endpoints.begin(), endpoints.end());
                socket.close();
                return;
            } catch (...) {
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
            }
        }

        throw std::runtime_error("Timed out while waiting for ws_server to accept connections");
    }

    std::string binary_path_;
    fs::path runtime_dir_;
    pid_t pid_ = -1;
};
#endif

class WebSocketProtocolTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() {
#ifdef __unix__
        const fs::path runtime_dir = fs::current_path() / "runtime" / "ws_protocol";
        server_process_ = std::make_unique<ServerProcess>(WS_SERVER_BINARY, runtime_dir);
        ASSERT_NO_THROW(server_process_->start());
#endif
    }

    static void TearDownTestSuite() {
#ifdef __unix__
        server_process_.reset();
#endif
    }

#ifdef __unix__
    static inline std::unique_ptr<ServerProcess> server_process_;
#endif
};

}  // namespace

TEST_F(WebSocketProtocolTest, SignupLoginCreateListDeleteProject) {
#ifndef __unix__
    GTEST_SKIP() << "Integration test currently requires a Unix-like environment.";
#else
    asio::io_context ioc;
    tcp::resolver resolver{ioc};
    auto endpoints = resolver.resolve(kHost, kPort);

    tcp::socket socket{ioc};
    asio::connect(socket, endpoints.begin(), endpoints.end());

    ws::stream<tcp::socket> sock{std::move(socket)};
    sock.handshake(std::string(kHost) + ":" + kPort, "/");

    int request_id = 1;
    const std::string user = "u_" + unique_suffix();
    const std::string pass = "pass_" + unique_suffix();

    {
        const auto resp = send_request(sock, request_id++, "req.auth.signup",
                                       json{{"username", user}, {"password", pass}});
        EXPECT_EQ(resp.value("type", ""), "res.auth.signup_ok") << resp.dump(2);
    }

    {
        const auto resp = send_request(sock, request_id++, "req.auth.login",
                                       json{{"username", user}, {"password", pass}});
        EXPECT_EQ(resp.value("type", ""), "res.auth.login_ok") << resp.dump(2);
    }

    int project_id = -1;
    {
        const auto resp = send_request(sock, request_id++, "req.project.create",
                                       json{{"name", "proj_" + unique_suffix()}});
        ASSERT_EQ(resp.value("type", ""), "res.project.create_ok") << resp.dump(2);
        project_id = resp["payload"].value("projectId", -1);
        EXPECT_GT(project_id, 0);
    }

    {
        const auto resp = send_request(sock, request_id++, "req.project.list", json::object());
        ASSERT_EQ(resp.value("type", ""), "res.project.list_ok") << resp.dump(2);
        const auto project_list = resp["payload"].value("projectList", json::array());
        const bool found = std::any_of(project_list.begin(), project_list.end(), [project_id](const json& project) {
            return project.value("id", -1) == project_id;
        });
        EXPECT_TRUE(found);
    }

    {
        const auto resp = send_request(sock, request_id++, "req.project.delete",
                                       json{{"projectId", project_id}});
        ASSERT_EQ(resp.value("type", ""), "res.project.deleted") << resp.dump(2);
        EXPECT_TRUE(resp["payload"].value("success_state", false));
    }

    {
        const auto resp = send_request(sock, request_id++, "req.project.list", json::object());
        ASSERT_EQ(resp.value("type", ""), "res.project.list_ok") << resp.dump(2);
        const auto project_list = resp["payload"].value("projectList", json::array());
        const bool found = std::any_of(project_list.begin(), project_list.end(), [project_id](const json& project) {
            return project.value("id", -1) == project_id;
        });
        EXPECT_FALSE(found);
    }

    sock.close(ws::close_code::normal);
#endif
}
