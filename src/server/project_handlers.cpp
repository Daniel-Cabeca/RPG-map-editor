#include "project_handlers.h"
#include "server_context.h"
#include "database_manager.h"
#include "server_utils.h"
#include "project_state.h"
#include "session_manager.h"
#include "chat_handlers.h"

bool handle_project_request(const std::shared_ptr<Session>& session,
                           const std::string& type,
                           const json& payload,
                           const json& reqId) {
    do {
if (type == "req.project.create") {
    std::string name = payload.value("name", "");
    int creatorId = session->userId;
    int mapWidthPx = payload.value("mapWidthPx", 1500);
    int mapHeightPx = payload.value("mapHeightPx", 1500);
    int scaleMeters = payload.value("scaleMeters", 1);
    int scalePixels = payload.value("scalePixels", 1);
    double metersPerPixel = payload.value("metersPerPixel", 1.0);
    if (name.empty() || name.size() > 100) {
        send_to_session(session, make_message("err.project",
            json{ {"message","Nom de projet invalide (1-100 caracteres)"} }, reqId));
        continue;
    }
    if (mapWidthPx <= 0 || mapHeightPx <= 0) {
        send_to_session(session, make_message("err.project",
            json{ {"message","Dimensions invalides : largeur et hauteur doivent être strictement positives"} }, reqId));
        continue;
    }
    if (scaleMeters <= 0 || scalePixels <= 0 || !std::isfinite(metersPerPixel) || metersPerPixel <= 0.0) {
        send_to_session(session, make_message("err.project",
            json{ {"message","Échelle invalide : les valeurs mètres/pixels doivent être strictement positives"} }, reqId));
        continue;
    }
    int projectId = g_db->create_project(name, creatorId, mapWidthPx, mapHeightPx, scaleMeters, scalePixels, metersPerPixel);
    if (projectId > 0) {
        send_to_session(session, make_message("res.project.create_ok",
            json{ {"projectId", projectId} }, reqId));
    } else {
        send_to_session(session, make_message("err.project",
            json{ {"message","Erreur lors de la creation du projet"} }, reqId));
    }
    continue;
}

// ----------------------------------------------------------------
// LIST PROJECTS
// ----------------------------------------------------------------
if (type == "req.project.list") {
    auto projectList = g_db->get_project_list_for_user(session->userId);
    send_to_session(session, make_message("res.project.list_ok", json{ {"projectList", projectList} }, reqId));
    continue;
}

// ----------------------------------------------------------------
// DELETE PROJECT
// ----------------------------------------------------------------
if (type == "req.project.delete") {
    if (!payload.contains("projectId") || !payload["projectId"].is_number_integer()) {
        send_to_session(session, make_message("err.invalid_payload",
            json{ {"code","ERR_INVALID_PAYLOAD"},
                  {"message","projectId manquant ou invalide"} }, reqId));
        continue;
    }

    int projectId = payload["projectId"].get<int>();
    if (projectId <= 0) {
        send_to_session(session, make_message("err.invalid_payload", json{{"code","ERR_INVALID_PAYLOAD"},{"message","projectId manquant ou invalide"}}, reqId));
        continue;
    }

    std::string role = g_db->get_user_role_in_project(projectId, session->userId);
    if (role != "owner") {
        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_UNAUTHORIZED"},{"message","Seul le propriétaire peut supprimer ce projet"}}, reqId));
        continue;
    }

    bool ok = g_db->delete_project(projectId);
    if (ok) {
        const std::string projectIdStr = std::to_string(projectId);

        {
            std::lock_guard<std::mutex> lk(g_stateMutex);
            evict_project_room_locked(projectIdStr);
        }

        {
            std::lock_guard<std::mutex> lk(g_projectsMutex);
            g_projects.erase(projectIdStr);
        }

        send_to_session(session, make_message("res.project.deleted",
            json{ {"success_state", true} }, reqId));

        // Après suppression, les permissions n'existent plus : on notifie donc
        // tous les clients connectés pour qu'ils rechargent leur liste de projets.
        broadcast_to_all(
            make_message("evt.project.list.changed",
                json{
                    {"projectId", projectId},
                    {"action", "deleted"}
                })
        );
    } else {
        send_to_session(session, make_message("err.project",
            json{ {"message","Erreur lors de la suppression"} }, reqId));
    }
    continue;
}

// ----------------------------------------------------------------
// RENAME PROJECT
// ----------------------------------------------------------------
if (type == "req.project.rename") {
    std::string name = payload.value("name", "");
    int projectId    = payload["projectId"].get<int>();

    if (projectId <= 0 || name.empty() || name.size() > 100) {
        send_to_session(session, make_message("err.invalid_payload",
        json{{"code","ERR_INVALID_PAYLOAD"},{"message","projectId ou name invalide"}}, reqId));
        continue;
    }

    std::string role = g_db->get_user_role_in_project(projectId, session->userId);
    if (role != "owner" && role != "editor") {
        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_UNAUTHORIZED"},{"message","Permissions insuffisantes"}}, reqId));
        continue;
    }

    bool ok = g_db->rename_project(projectId, name);
    if (ok) {
        send_to_session(session, make_message("res.project.renamed",
            json{ {"success_state", true} }, reqId));

    broadcast_to_project_members(projectId, make_message("evt.project.list.changed", json{{"projectId", projectId}}),session->id);

    } else {
        send_to_session(session, make_message("err.project",
            json{ {"message","Erreur lors du renommage"} }, reqId));
    }
    continue;
}

// ----------------------------------------------------------------
// JOIN PROJECT
// ----------------------------------------------------------------
if (type == "req.project.join") {
    if (!payload.contains("projectId") || !payload["projectId"].is_number_integer()) {
        send_to_session(session, make_message("err.invalid_payload", json{ {"code","ERR_INVALID_PAYLOAD"}, {"message","payload.projectId manquant"} }, reqId));
        continue;
    }

    int projectIdInt = payload["projectId"].get<int>();
    std::string role = g_db->get_user_role_in_project(projectIdInt, session->userId);
    if (role.empty()) {
        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_UNAUTHORIZED"},{"message","Vous n'avez pas accès à ce projet"}}, reqId));
        continue;
    }

    std::string projectId = std::to_string(projectIdInt);
    const ProjectMetaData projectMeta = g_db->get_project_metadata(projectIdInt);

    std::string oldProject;
    bool changedProject = false;

    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        oldProject = session->currentProjectId;

        if (oldProject != projectId) {
            leave_current_room_locked(session);
            session->currentProjectId = projectId;
            g_rooms[projectId].insert(session->id);
            changedProject = true;
        }
    }

    if (!oldProject.empty() && oldProject != projectId) {
        broadcast_to_room(oldProject, make_message("evt.presence.leave",
            json{ {"projectId", oldProject},
                  {"connId",    session->id},
                  {"userId",    session->userId},
                  {"username",  session->username},
                  {"reason",    "switch_project"} }
        ), session->id);

        publish_chat_notification(
            std::stoi(oldProject),
            session->username + " a quitté le projet."
        );
    }

    auto ps      = get_project_state(projectId);
    auto history = g_db->load_events(projectId);

    send_to_session(session, make_message("res.project.joined",
        json{ {"projectId",  projectId},
              {"role",       role},
              {"mapWidthPx", projectMeta.mapWidthPx},
              {"mapHeightPx", projectMeta.mapHeightPx},
              {"scaleMeters", projectMeta.scaleMeters},
              {"scalePixels", projectMeta.scalePixels},
              {"metersPerPixel", projectMeta.metersPerPixel},
              {"currentSeq", ps->serverSeq},
              {"eventCount", history.size()},
              {"history",    history} }, reqId));

    if (changedProject) {
        broadcast_to_room(projectId, make_message("evt.presence.join",
            json{ {"projectId", projectId},
                  {"connId",    session->id},
                  {"userId",    session->userId},
                  {"username",  session->username} }
        ), session->id);

        publish_chat_notification(
            projectIdInt,
            session->username + " a rejoint le projet.",
            session->id
        );
    }

    std::cout << "Client " << session->id
              << " (user=" << session->username << ")"
              << " joined project " << projectId
              << " (seq=" << ps->serverSeq
              << ", history=" << history.size() << " events)\n";
    continue;
}

// ----------------------------------------------------------------
// LEAVE CURRENT PROJECT ROOM
// ----------------------------------------------------------------
if (type == "req.project.leave_room") {
    std::string leftProject;

    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        leftProject = session->currentProjectId;
        leave_current_room_locked(session);
    }

    if (!leftProject.empty()) {
        broadcast_to_room(leftProject, make_message("evt.presence.leave",
            json{ {"projectId", leftProject},
                  {"connId",    session->id},
                  {"userId",    session->userId},
                  {"username",  session->username},
                  {"reason",    "leave_room"} }
        ), session->id);

        publish_chat_notification(
            std::stoi(leftProject),
            session->username + " a quitté le projet."
        );
    }

    send_to_session(session, make_message("res.project.left_room",
        json{{"success_state", true}}, reqId));

    continue;
}

// ----------------------------------------------------------------
// EXPORT PROJECT SNAPSHOT
// ----------------------------------------------------------------
if (type == "req.project.export_snapshot") {
    if (!payload.contains("projectId") || !payload["projectId"].is_number_integer()) {
        send_to_session(session, make_message("err.invalid_payload",
            json{ {"code","ERR_INVALID_PAYLOAD"}, {"message","payload.projectId manquant"} }, reqId));
        continue;
    }

    const int projectIdInt = payload["projectId"].get<int>();
    if (projectIdInt <= 0) {
        send_to_session(session, make_message("err.invalid_payload",
            json{ {"code","ERR_INVALID_PAYLOAD"}, {"message","payload.projectId invalide"} }, reqId));
        continue;
    }

    const std::string role = g_db->get_user_role_in_project(projectIdInt, session->userId);
    if (role.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{{"code","ERR_UNAUTHORIZED"},{"message","Vous n'avez pas accès à ce projet"}}, reqId));
        continue;
    }

    const ProjectMetaData projectMeta = g_db->get_project_metadata(projectIdInt);
    const auto history = g_db->load_events(std::to_string(projectIdInt));

    send_to_session(session, make_message("res.project.export_snapshot",
        json{ {"projectId", projectIdInt},
              {"name", projectMeta.name},
              {"role", role},
              {"mapWidthPx", projectMeta.mapWidthPx},
              {"mapHeightPx", projectMeta.mapHeightPx},
              {"scaleMeters", projectMeta.scaleMeters},
              {"scalePixels", projectMeta.scalePixels},
              {"metersPerPixel", projectMeta.metersPerPixel},
              {"eventCount", history.size()},
              {"history", history} }, reqId));

    continue;
}

// ----------------------------------------------------------------
// UPDATE PROJECT MEMBER LIST
// ----------------------------------------------------------------
if(type == "req.project.members.list") {
    int projectId = payload.value("projectId", 0);
    if (projectId <= 0) {
        send_to_session(session, make_message("err.invalid_payload", json{{"code","ERR_INVALID_PAYLOAD"},{"message","projectId invalide"}}, reqId));
        continue;
    }

    std::string role = g_db->get_user_role_in_project(projectId, session->userId);
    if (role != "owner") {
        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_UNAUTHORIZED"},{"message","Seul le propriétaire peut voir cette liste"}}, reqId));
        continue;
    }

    auto members = g_db->get_project_members(projectId);

    send_to_session(session, make_message("res.project.members.list_ok", json{ {"projectId", projectId}, {"membersList", members}}, reqId));
    continue;
}

// ----------------------------------------------------------------
// CHANGE PROJECT MEMBER ROLE
// ----------------------------------------------------------------
if (type == "req.project.member.update_role") {
    int projectId     = payload.value("projectId", 0);
    int targetUserId  = payload.value("targetUserId", 0);
    std::string newRole = payload.value("newRole", "");

    if (projectId <= 0 || targetUserId <= 0 || !is_valid_project_role(newRole)) {
        send_to_session(session, make_message("err.invalid_payload", json{{"code","ERR_INVALID_PAYLOAD"},{"message","Paramètres invalides"}}, reqId));
        continue;
    }

    std::string requesterRole = g_db->get_user_role_in_project(projectId, session->userId);
    if (!can_manage_permissions(requesterRole)) {
        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_UNAUTHORIZED"},{"message","Seul le propriétaire peut modifier les rôles"}}, reqId));
        continue;
    }

    if (!g_db->user_has_access_to_project(projectId, targetUserId)) {
        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_NOT_FOUND"},{"message","Membre introuvable dans ce projet"}}, reqId));
        continue;
    }

    bool ok = false;

    if (newRole == "owner") {
        ok = g_db->transfer_project_ownership(projectId, session->userId, targetUserId);
    } 

    else {
        if (targetUserId == session->userId) {
            send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_CONFLICT"},{"message","Le propriétaire ne peut pas se rétrograder lui-même ici"}}, reqId));
            continue;
        }
        ok = g_db->update_project_member_role(projectId, targetUserId, newRole);
    }

    if (!ok) {
        send_to_session(session, make_message("err.project", json{{"message","Impossible de modifier le rôle"}}, reqId));
        continue;
    }

    auto members = g_db->get_project_members(projectId);

    //1) Reponse a la requête
    send_to_session(session, make_message("res.project.member.role_updated",
        json{
            {"success_state", true},
            {"projectId", projectId},
            {"targetUserId", targetUserId},
            {"role", newRole}
        }, reqId));

    //2) Broadcast / evenements construits une seule fois
    auto evtMembers = make_message("evt.project.members.updated",
        json{
            {"projectId", projectId},
            {"members", members}
        });

    auto evtListChanged = make_message("evt.project.list.changed",
        json{
            {"projectId", projectId}
        });

    // 3) notifier le demandeur
    send_to_session(session, evtMembers);
    send_to_session(session, evtListChanged);

    // 4) notifier les autres membres
    broadcast_to_project_members(projectId, evtMembers, session->id);
    broadcast_to_project_members(projectId, evtListChanged, session->id);

    continue;
}


// ----------------------------------------------------------------
// REMOVE MEMBER FROM PROJECT
// ----------------------------------------------------------------
if (type == "req.project.member.remove") {
    int projectId    = payload.value("projectId", 0);
    int targetUserId = payload.value("targetUserId", 0);

    if (projectId <= 0 || targetUserId <= 0) {
        send_to_session(session, make_message("err.invalid_payload", json{{"code","ERR_INVALID_PAYLOAD"},{"message","Paramètres invalides"}}, reqId));
        continue;
    }

    std::string requesterRole = g_db->get_user_role_in_project(projectId, session->userId);
    if (!can_manage_permissions(requesterRole)) {
        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_UNAUTHORIZED"},{"message","Seul le propriétaire peut retirer un membre"}}, reqId));
        continue;
    }

    if (targetUserId == session->userId) {
        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_CONFLICT"},{"message","Le propriétaire ne peut pas se supprimer lui-même"}}, reqId));
        continue;
    }

    std::string targetRole = g_db->get_user_role_in_project(projectId, targetUserId);
    if (targetRole.empty()) {
        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_NOT_FOUND"},{"message","Membre introuvable"}}, reqId));
        continue;
    }

    if (targetRole == "owner" && g_db->count_project_owners(projectId) <= 1) {
        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_CONFLICT"},{"message","Impossible de supprimer le dernier propriétaire"}}, reqId));
        continue;
    }

    bool ok = g_db->remove_project_member(projectId, targetUserId);
    if (!ok) {
        send_to_session(session, make_message("err.project", json{{"message","Impossible de supprimer ce membre"}}, reqId));
        continue;
    }

    auto members = g_db->get_project_members(projectId);

    send_to_session(session, make_message("res.project.member.removed",
        json{
            {"success_state", true},
            {"projectId", projectId},
            {"targetUserId", targetUserId}
        }, reqId));



    send_to_user(targetUserId,                                                // prévenir directement l'utilisateur retiré
        make_message("evt.project.list.changed",
        json{
        {"projectId", projectId}
        })
    );

    broadcast_to_project_members(                                               // prévenir les membres restants du meme projet
        projectId,
        make_message("evt.project.members.updated",
            json{
                {"projectId", projectId},
                {"members", members}
            })
    );

    broadcast_to_project_members(
        projectId,
        make_message("evt.project.list.changed",
            json{
                {"projectId", projectId}
            })
    );

    continue;
}


// ----------------------------------------------------------------
// LEAVE PROJECT
// ----------------------------------------------------------------
if (type == "req.project.member.leave") {
    int projectId    = payload.value("projectId", 0);
    int targetUserId = session->userId;

    if (projectId <= 0 || targetUserId <= 0) {
        send_to_session(session, make_message("err.invalid_payload", json{{"code","ERR_INVALID_PAYLOAD"},{"message","Paramètres invalides"}}, reqId));
        continue;
    }

    std::string requesterRole = g_db->get_user_role_in_project(projectId, session->userId);

    // std::string targetRole = g_db->get_user_role_in_project(projectId, targetUserId);        MAUVAIS, FAILLE DE SECURITE


    if (requesterRole == "owner" && g_db->count_project_owners(projectId) <= 1) {
        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_CONFLICT"},{"message"," Le dernier propriétaire ne peut pas quitter le projet"}}, reqId));
        continue;
    }

    if (requesterRole.empty()) {
        send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_NOT_FOUND"},{"message","Membre introuvable"}}, reqId));
        continue;
    }

    bool ok = g_db->remove_project_member(projectId, targetUserId);
    if (!ok) {
        send_to_session(session, make_message("err.project", json{{"message","Impossible de quitter le projet"}}, reqId));
        continue;
    }

    auto members = g_db->get_project_members(projectId);

    send_to_session(session, make_message("res.project.member.left",
        json{
            {"success_state", true},
            // {"projectId", projectId},                                               //NO NEED TO SEND PROJECTID AND TARGETUSERID
            // {"targetUserId", targetUserId}
        }, reqId));



    send_to_user(targetUserId,                                                // prévenir directement l'utilisateur retiré  (lui enlever le projet de sa liste)
        make_message("evt.project.list.changed",
        json{
        // {"projectId", projectId}
        })
    );

    //
    broadcast_to_project_members(                                               // prévenir les membres restants du meme projet
        projectId,
        make_message("evt.project.members.updated",
            json{
                // {"projectId", projectId},
                {"members", members}
            })
    );

    //update project list chez tout le monde
    broadcast_to_project_members(
        projectId,
        make_message("evt.project.list.changed",
            json{
                {"projectId", projectId}    
            })
    );

    continue;
}

// ----------------------------------------------------------------
// DUPLICATE PROJECT
// ----------------------------------------------------------------
if (type == "req.project.duplicate") {
    int projectId = payload.value("projectId", 0);

    if (projectId <= 0) {
        send_to_session(session, make_message(
            "err.invalid_payload",
            json{
                {"code", "ERR_INVALID_PAYLOAD"},
                {"message", "projectId invalide"}
            },
            reqId
        ));
        continue;
    }

    std::string role = g_db->get_user_role_in_project(projectId, session->userId);
    if (role.empty()) {                                                                    //CAS OU L'UTILISATEUR N'EST PAS DANS LE PROJET ////A MODIFIER////
        send_to_session(session, make_message(
            "err.operation_failed",
            json{
                {"code", "ERR_UNAUTHORIZED"},
                {"message", "Vous n'avez pas accès à ce projet"}
            },
            reqId
        ));
        continue;
    }

    int newProjectId = g_db->duplicate_project(projectId, session->userId);

    if (newProjectId < 0) {
        send_to_session(session, make_message(
            "err.project",
            json{
                {"success_state", false},
                {"message", "Impossible de dupliquer le projet"}                        //potentiellement modifier la structure du message erreur !!!!
            },
            reqId
        ));
        continue;
    }

    else{
        send_to_session(session, make_message(
        "res.project.duplicated",
        json{
            {"success_state", true},
            {"projectId", newProjectId}
        },
        reqId
        ));

    send_to_session(session, make_message(
        "evt.project.list.changed",
        json{
            {"projectId", newProjectId},
            {"action", "duplicated"}
        }
        ));
    }
    continue;
}



// ----------------------------------------------------------------
// SHARE PROJECT
// ----------------------------------------------------------------
if (type == "req.project.share") {
    int userId = session->userId;
    int projectId = payload["projectId"].get<int>();
    std::string new_role = payload.value("role","");

    // verify that the user can send this type of invite
    // fonction qui verif si user = proprio, sinon verif que le role attribué est designer, et verif que role = userId role, sinon ok
    if (!g_db->verif_role(userId,projectId,new_role)){
        send_to_session(session, make_message("err.project",
            json{ {"message","requete nécessite + grande authorité"} }, reqId));
        continue;
    }
    // generate and add new unique code to share_code table, along role and projectId
    std::string code = g_db->add_code(projectId,new_role);
    if (code.size() == 8) { // code's length is always 8 characters
        send_to_session(session, make_message("res.project.shared",
            json{ {"code", code} }, reqId));
    } else {
        send_to_session(session, make_message("err.project",
            json{ {"message","Erreur lors du partage"} }, reqId));
    }
    continue;
}

// ----------------------------------------------------------------
// JOIN PROJECT MEMBER LIST
// ----------------------------------------------------------------

if (type == "req.member.join"){
    int userId = session->userId;
    std::string code = payload.value("code","");
    int projectId;
    if ((projectId = g_db->check_used_code(code)) == -1){
        send_to_session(session, make_message("err.project",
            json{ {"message","Code invalide"} }, reqId));
        continue;
    }

    if (!g_db->valid_user(userId,projectId)){
        bool success = g_db->add_project_member(userId,code);
        if(success){
            send_to_session(session, make_message("member.joined",
            json{ {"message","Successfuly joined"} }, reqId));
        }
        else{
            send_to_session(session, make_message("err.project",
            json{ {"message","Erreur critique de la base de données"} }, reqId));
        }
    }
    else{
        send_to_session(session, make_message("err.project",
            json{ {"message","Vous faites déja partie du projet"} }, reqId));
    }
    continue;
}
        return false;
    } while (false);

    return true;
}
