#include "chat_handlers.h"
#include "server_context.h"
#include "database_manager.h"
#include "server_utils.h"
#include "project_state.h"
#include "session_manager.h"
#include <ctime>
bool handle_chat_request(const std::shared_ptr<Session>& session,
                           const std::string& type,
                           const json& payload,
                           const json& reqId) {
    do {
        if (type == "req.chat.message.send"){
            /*needs message content,
                user id,
                project id.
                time of sending is created here*/
            std::string textmessage = payload.value("message","");
            int userId = payload["userId"].get<int>();
            int projectId = payload["projectId"].get<int>();

            time_t t = time(nullptr);
            struct tm d;
            localtime_r(&t, &d);
            char out[10];
            strftime(out, 10, "%H:%M", &d);
            std::string time = std::string(out);

            if (textmessage.size() <= 0){
                /*erreur msg invalide*/
                send_to_session(session,make_message("err.invalid.message",
                    json{{"message","invalid message length"}}, reqId));
                continue;
            }
            //modif verif_role pour l'utiliser ici
            if (!g_db->valid_user(userId,projectId)){
                /*erreur utilisateur invalide*/
                send_to_session(session,make_message("err.invalid.user",
                    json{{"message","invalid user, you cannot send messages in this project"}},
                        reqId));
                continue;
            }
            // Add new message to the chat_message table
            if (g_db->add_message(userId,projectId,textmessage,time)){
                send_to_session(session,make_message("chat.message.sent",
                    json{{"message","message successfuly sent"}}, reqId));

                broadcast_to_project_members(projectId,make_message("chat.message.sent",
                    json{{"message","message successfuly sent"}}, reqId));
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
    int userId = payload["userId"].get<int>();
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
