#include "ws_server.h"
#include "server_context.h"
#include "server_utils.h"
#include "database_manager.h"
#include "session_manager.h"
#include "project_state.h"
#include "auth_handlers.h"
#include "project_handlers.h"
#include "drawing_handlers.h"
#include "chat_handlers.h"

#include <cstdlib>
#include <limits>

// ============================================================================
// SESSION THREAD
// ============================================================================

static void session_thread(std::shared_ptr<Session> session) {
    try {
        session->wss.set_option(ws::stream_base::timeout::suggested(beast::role_type::server));
        session->wss.accept();
        std::cout << "WebSocket handshake OK (connId=" << session->id << ")\n";

        for (;;) {
            beast::flat_buffer buffer;
            beast::error_code  ec;

            session->wss.read(buffer, ec);
            if (ec == ws::error::closed) {
                std::cout << "Client closed cleanly (connId=" << session->id << ")\n";
                break;
            }
            if (ec) {
                std::cout << "Read error (connId=" << session->id << "): " << ec.message() << "\n";
                break;
            }

            std::string raw = beast::buffers_to_string(buffer.data());

            try {
                json in = json::parse(raw);

                std::string typeForLog = "<missing>";
                if (in.contains("type") && in["type"].is_string()) {
                    typeForLog = in["type"].get<std::string>();
                }

                std::cout << "RECV (connId=" << session->id
                          << ", type=" << typeForLog
                          << ", size=" << raw.size() << " bytes)\n";

                if (!in.contains("type") || !in["type"].is_string()) {
                    send_to_session(session, make_message("err.invalid_payload",
                        json{ {"code","ERR_INVALID_PAYLOAD"}, {"message","Missing/invalid type"} }
                    ));
                    continue;
                }

                std::string type    = in["type"].get<std::string>();
                json        payload = in.value("payload", json::object());

                if (handle_auth_request(session, type, payload)) {
                    continue;
                }

                // ----------------------------------------------------------------
                // VERIFICATION AUTH — toutes les operations suivantes l'exigent
                // ----------------------------------------------------------------
                if (!session->isAuthenticated) {
                    send_to_session(session, make_message("err.operation_failed",
                        json{ {"code","ERR_UNAUTHORIZED"},
                              {"message","Authentification requise"} }));
                    continue;
                }

                if (handle_project_request(session, type, payload)) {
                    continue;
                }

                if (handle_drawing_request(session, type, payload)) {
                    continue;
                }

                if (handle_chat_request(session, type, payload)) {
                    continue;
                }

                // ----------------------------------------------------------------
                // Type inconnu
                // ----------------------------------------------------------------
                send_to_session(session, make_message("err.invalid_payload",
                    json{ {"code","ERR_INVALID_PAYLOAD"},
                          {"message","Type de message inconnu: " + type} }));

            } catch (const std::exception& e) {
                std::cout << "Invalid JSON received (connId=" << session->id
                          << ", size=" << raw.size() << " bytes)\n";

                send_to_session(session, make_message("err.invalid_payload",
                    json{ {"code","ERR_INVALID_PAYLOAD"},
                          {"message","JSON invalide"},
                          {"details", e.what()} }
                ));
            }
        }

    } catch (const std::exception& e) {
        std::cerr << "Session exception (connId=" << session->id << "): " << e.what() << "\n";
    }

    // ---- Nettoyage a la deconnexion ----
    std::string leftProject;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        leftProject = session->currentProjectId;
        leave_current_room_locked(session);
        g_sessions.erase(session->id);
    }

    if (!leftProject.empty()) {
        broadcast_to_room(leftProject, make_message("evt.presence.leave",
            json{ {"projectId", leftProject},
                  {"connId",    session->id},
                  {"userId",    session->userId},
                  {"username",  session->username},
                  {"reason",    "disconnect"} }
        ), session->id);

        publish_chat_notification(std::stoi(leftProject), session->username + " a quitté le projet.", session->id);
    }

    std::cout << "Session ended (connId=" << session->id << ")\n";
}

// ============================================================================
// MAIN
// ============================================================================

namespace {
constexpr unsigned short kDefaultServerPort = 9002;

unsigned short read_server_port(int argc, char* argv[]) {
    if (argc < 2 || argv[1] == nullptr) {
        return kDefaultServerPort;
    }

    char* end = nullptr;
    const unsigned long parsed = std::strtoul(argv[1], &end, 10);
    if (end == argv[1] || *end != '\0' || parsed == 0 || parsed > std::numeric_limits<unsigned short>::max()) {
        std::cerr << "Port invalide fourni en argument, utilisation du port "
                  << kDefaultServerPort << "\n";
        return kDefaultServerPort;
    }

    return static_cast<unsigned short>(parsed);
}
} // namespace

int main(int argc, char* argv[]) {
    try {
        const unsigned short serverPort = read_server_port(argc, argv);

        g_db = std::make_unique<DatabaseManager>("project_data.db");

        std::thread autosave_worker(autosave_thread);

        asio::io_context ioc;
        tcp::endpoint    ep{ asio::ip::address_v4::any(), serverPort };
        tcp::acceptor    acceptor{ ioc };
        acceptor.open(ep.protocol());
        acceptor.set_option(asio::socket_base::reuse_address(true));
        acceptor.bind(ep);
        acceptor.listen();

        std::cout << " WebSocket server listening on all IPv4 interfaces: 0.0.0.0:"
                  << serverPort << "\n";
        std::cout << " Local client URL: ws://127.0.0.1:" << serverPort << "\n";
        std::cout << " Other laptop URL: ws://<server-lan-ip>:" << serverPort << "\n";
        std::cout << " Database: project_data.db\n";

        std::atomic<ConnId> nextConnId{ 1 };

        for (;;) {
            tcp::socket socket{ ioc };
            acceptor.accept(socket);

            std::cout << " TCP client connected from "
                      << socket.remote_endpoint().address().to_string()
                      << ":" << socket.remote_endpoint().port() << "\n";

            auto session = std::make_shared<Session>(std::move(socket));
            session->id = nextConnId++;

            {
                std::lock_guard<std::mutex> lk(g_stateMutex);
                g_sessions[session->id] = session;
            }

            std::thread(session_thread, session).detach();
        }

        g_autosave_running = false;
        autosave_worker.join();

    } catch (const std::exception& e) {
        std::cerr << " Fatal server error: " << e.what() << "\n";
        return 1;
    }
}