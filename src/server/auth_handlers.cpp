#include "auth_handlers.h"
#include "server_context.h"
#include "database_manager.h"
#include "server_utils.h"
#include "project_state.h"
#include "session_manager.h"

bool handle_auth_request(const std::shared_ptr<Session>& session,
                           const std::string& type,
                           const json& payload) {
    do {
if (type == "req.auth.signup") {
    std::string user = payload.value("username", "");
    std::string pass = payload.value("password", "");

    if (!validate_username(user)) {
        send_to_session(session, make_message("err.auth",
            json{ {"code","ERR_INVALID_USERNAME"},
                  {"message","Le pseudonyme doit faire entre 3 et 15 caracteres (lettres, chiffres, _)"} }
                ));
        continue;
    }
    if (!validate_password(pass)) {
        send_to_session(session, make_message("err.auth",
            json{ {"code","ERR_INVALID_PASSWORD"},
                  {"message","Le mot de passe doit faire au moins 4 caracteres"} }
                ));
        continue;
    }

    int userId = g_db->signup_user(user, pass);
    if (userId > 0) {
        send_to_session(session, make_message("res.auth.signup_ok",
            json{ {"userId", userId} }
        ));
    } else if (userId == -2) {
        send_to_session(session, make_message("err.auth",
            json{ {"code","ERR_USERNAME_EXISTS"},
                  {"message","Ce pseudonyme est deja pris"} }
                ));
    } else {
        send_to_session(session, make_message("err.auth",
            json{ {"code","ERR_SERVER_ERROR"},
                  {"message","Erreur interne lors de l'inscription"} }
                ));
    }
    continue;
}

// ----------------------------------------------------------------
// LOGIN
// ----------------------------------------------------------------
if (type == "req.auth.login") {
    std::string user = payload.value("username", "");
    std::string pass = payload.value("password", "");

    if (!validate_username(user) || !validate_password(pass)) {
        send_to_session(session, make_message("err.auth",
            json{ {"code","ERR_AUTH_FAILED"},
                  {"message","Identifiants invalides"} }
                ));
        continue;
    }

    int userId = g_db->login_user(user, pass);
    if (userId > 0) {
        session->isAuthenticated = true;
        session->userId          = userId;
        session->username        = user;
        send_to_session(session, make_message("res.auth.login_ok",
            json{ {"userId", userId} }
        ));
    } else {
        send_to_session(session, make_message("err.auth",
            json{ {"code","ERR_AUTH_FAILED"},
                  {"message","Identifiants invalides"} }
                ));
    }
    continue;
}
        return false;
    } while (false);

    return true;
}
