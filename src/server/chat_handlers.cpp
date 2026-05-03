#include "chat_handlers.h"
#include "server_context.h"
#include "database_manager.h"
#include "server_utils.h"
#include "project_state.h"
#include "session_manager.h"

#include <ctime>

static std::string current_chat_time()
{
    time_t t = time(nullptr);
    struct tm d;
    localtime_r(&t, &d);

    char out[10];
    strftime(out, sizeof(out), "%H:%M", &d);

    return std::string(out);
}

void publish_chat_notification(int projectId,
                               const std::string& message,
                               ConnId exceptId)
{
    if (projectId <= 0 || message.empty()) {
        return;
    }

    std::string time = current_chat_time();

    if (!g_db->add_system_message(projectId, message, time)) {
        return;
    }

    json broadcastPayload = {
        {"message", message},
        {"content", message},
        {"time", time},
        {"isNotification", true}
    };

    broadcast_to_room(
        std::to_string(projectId),
        make_message("evt.chat.message", broadcastPayload),
        exceptId
    );
}

bool handle_chat_request(const std::shared_ptr<Session>& session,
                           const std::string& type,
                           const json& payload,
                           const json& reqId) {
    do {
        if (type == "req.chat.message.send"){
            /*needs message content,
                project id.
                time of sending is created here*/
            if (!payload.contains("projectId")) {
                send_to_session(session, make_message("err.bad.request", 
                    {{"message", "Missing projectId"}}, reqId));
                continue;
            }
            std::string textmessage = payload.value("message","");
            int projectId = payload["projectId"].get<int>();
            int userId = session->userId;

            std::string time = current_chat_time();

            if (textmessage.size() <= 0){
                /*erreur msg invalide*/
                send_to_session(session,make_message("err.invalid.message",
                    json{{"message","empty message"}}, reqId));
                continue;
            }
            //modif verif_role pour l'utiliser ici
            if (!g_db->valid_user(userId,projectId)){
                /*erreur utilisateur invalide*/
                send_to_session(session,make_message("err.invalid.user",
                    json{{"message","invalid access"}},
                        reqId));
                continue;
            }
            // Add new message to the chat_message table
            if (g_db->add_message(userId,projectId,textmessage,time)){
                send_to_session(session,make_message("chat.message.sent",
                    json{{"message","message successfuly sent"}}, reqId));

                // Send new chat message to all projects members
                std::string username = g_db->get_username(userId);
                json broadcastPayload = {
                    {"user", username},
                    {"username", username},
                    {"message", textmessage},
                    {"content", textmessage},
                    {"time", time},
                    {"isNotification", false}
                };
                broadcast_to_room(std::to_string(projectId),make_message("evt.chat.message",
                    broadcastPayload));
            }
            else {
                send_to_session(session,make_message("err.chat.message.send",
                    json{{"message","message failed to send"}}, reqId));
            }
            continue;
        }


        // ----------------------------------------------------------------
        // SHOW MESSAGES
        // ----------------------------------------------------------------
        if (type == "req.chat.message.show"){
            int userId = session->userId;
            int projectId = payload["projectId"].get<int>();
            if (!g_db->valid_user(userId,projectId)){
                send_to_session(session,make_message("err.invalid.user", 
                    json{{"message","invalid user, you cannot access the chat in this project"}},
                    reqId));
                continue;
            }
            std::vector<ChatMessage> messageList =  g_db->show_messages(projectId);
            send_to_session(session,make_message("chat.message.shown",
                json{{"contents",messageList}},reqId));
            continue;
        }
        return false;
    } while (false);

    return true;
}
