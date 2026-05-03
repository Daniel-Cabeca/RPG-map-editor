#include "drawing_handlers.h"
#include "server_context.h"
#include "database_manager.h"
#include "server_utils.h"
#include "project_state.h"
#include "session_manager.h"
#include "chat_handlers.h"

bool handle_drawing_request(const std::shared_ptr<Session>& session,
                           const std::string& type,
                           const json& payload,
                           const json& reqId) {
    do {
if (type == "req.layer.create") {
    std::string projectId;

    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (!can_edit_project_content(session, projectId, reqId)) {
        continue;
    }

    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{ {"code","ERR_NO_PROJECT"},
                  {"message","Rejoignez un projet d'abord"} }, reqId));
        continue;
    }

    std::string layerId = payload.value("layerId", "");
    std::string name    = payload.value("name", "");
    std::string layerType = payload.value("layerType", "pixel");

    if (layerId.empty()) {
        send_to_session(session, make_message("err.layer",
            json{ {"code","ERR_INVALID_PAYLOAD"},
                  {"message","layerId manquant"} }, reqId));
        continue;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    std::string   timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    g_db->save_event(projectId, layerId, "layer.create", payload.dump(), seq, timestamp);

    // Notifier les autres clients du projet en temps réel
    broadcast_to_room(projectId, make_message("evt.layer.created",
        json{ {"projectId", projectId},
              {"layerId",   layerId},
              {"name",      name},
              {"layerType", layerType},
              {"userId",    session->userId},
              {"username",  session->username} }
    ), session->id);

    send_to_session(session, make_message("res.layer.created",
        json{ {"ok", true}, {"layerId", layerId}, {"serverSeq", seq} }, reqId));

    std::cout << "Layer created (layerId=" << layerId
              << ") project=" << projectId << "\n";
    continue;
}

// ----------------------------------------------------------------
// DELETE LAYER
// ----------------------------------------------------------------
if (type == "req.layer.delete") 
{
    std::string projectId;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (!can_edit_project_content(session, projectId, reqId)) {
        continue;
    }

    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{ {"code","ERR_NO_PROJECT"},
                  {"message","Rejoignez un projet d'abord"} }, reqId));
        continue;
    }

    std::string layerId = payload.value("layerId", "");

    if (layerId.empty()) {
        send_to_session(session, make_message("err.layer",
            json{ {"code","ERR_INVALID_PAYLOAD"},
                  {"message","layerId manquant"} }, reqId));
        continue;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    std::string   timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    g_db->save_event(projectId, layerId, "layer.delete", payload.dump(), seq, timestamp);

    // Notifier les autres clients du projet en temps réel
    broadcast_to_room(projectId, make_message("evt.layer.deleted",
        json{ {"projectId", projectId},
              {"layerId",   layerId},
              {"userId",    session->userId},
              {"username",  session->username} }
    ), session->id);

    send_to_session(session, make_message("res.layer.deleted",
        json{ {"ok", true}, {"layerId", layerId}, {"serverSeq", seq} }, reqId));

    std::cout << "Layer deleted (layerId=" << layerId
              << ") project=" << projectId << "\n";
    continue;
}

//----------------------------------------------------------------
// CHANGE PRIORITY LAYER
//----------------------------------------------------------------
if (type == "req.layer.priority") {
    std::string projectId;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (!can_edit_project_content(session, projectId, reqId)) {
        continue;
    }

    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{ {"code","ERR_NO_PROJECT"},
                  {"message","Rejoignez un projet d'abord"} }, reqId));
        continue;
    }

    std::string layerId = payload.value("layerId", "");
    int newIndex        = payload.value("newIndex", -1);

    if (layerId.empty()) {
        send_to_session(session, make_message("err.layer",
            json{ {"code","ERR_INVALID_PAYLOAD"},
                  {"message","layerId manquant"} }, reqId));
        continue;
    }

    if (newIndex < 0) {
        send_to_session(session, make_message("err.layer",
            json{ {"code","ERR_INVALID_PAYLOAD"},
                  {"message","newIndex invalide"} }, reqId));
        continue;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    std::string   timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    g_db->save_event(projectId, layerId, "layer.priority", payload.dump(), seq, timestamp);

    broadcast_to_room(projectId, make_message("evt.layer.priority",
        json{ {"projectId", projectId},
              {"layerId",   layerId},
              {"newIndex",  newIndex},
              {"userId",    session->userId},
              {"username",  session->username} }
    ), session->id);

    send_to_session(session, make_message("res.layer.priority",
        json{ {"ok", true}, {"layerId", layerId}, {"serverSeq", seq} }, reqId));

    std::cout << "Layer moved (layerId=" << layerId
              << ", newIndex=" << newIndex
              << ") project=" << projectId << "\n";
    continue;
}
// ----------------------------------------------------------------
// LAYER OFFSET
// ----------------------------------------------------------------
if (type == "req.layer.offset") {
    std::string projectId;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (!can_edit_project_content(session, projectId, reqId)) {
        continue;
    }

    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{ {"code","ERR_NO_PROJECT"},
                  {"message","Rejoignez un projet d'abord"} }, reqId));
        continue;
    }

    std::string layerId = payload.value("layerId", "");
    int dx = payload.value("dx", 0);
    int dy = payload.value("dy", 0);

    if (layerId.empty()) {
        send_to_session(session, make_message("err.layer",
            json{ {"code","ERR_INVALID_PAYLOAD"},
                  {"message","layerId manquant"} }, reqId));
        continue;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    std::string   timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    g_db->save_event(projectId, layerId, "layer.offset", payload.dump(), seq, timestamp);

    broadcast_to_room(projectId, make_message("evt.layer.offset",
        json{ {"projectId", projectId},
              {"layerId",   layerId},
              {"dx",        dx},
              {"dy",        dy},
              {"userId",    session->userId},
              {"username",  session->username} }
    ), session->id);

    send_to_session(session, make_message("res.layer.offset",
        json{ {"ok", true}, {"layerId", layerId}, {"serverSeq", seq} }, reqId));

    std::cout << "Layer offset (layerId=" << layerId
              << ", dx=" << dx << ", dy=" << dy
              << ") project=" << projectId << "\n";
    continue;
}

// ----------------------------------------------------------------
// LAYER VISIBILITY
// ----------------------------------------------------------------
if (type == "req.layer.visibility") {
    std::string projectId;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (!can_edit_project_content(session, projectId, reqId)) {
        continue;
    }

    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{ {"code","ERR_NO_PROJECT"},
                  {"message","Rejoignez un projet d'abord"} }, reqId));
        continue;
    }

    std::string layerId = payload.value("layerId", "");
    bool visible = payload.value("visible", true);
    if (layerId.empty()) {
        send_to_session(session, make_message("err.layer",
            json{ {"code","ERR_INVALID_PAYLOAD"},
                  {"message","layerId manquant"} }, reqId));
        continue;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    std::string timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    g_db->save_event(projectId, layerId, "layer.visibility", payload.dump(), seq, timestamp);

    broadcast_to_room(projectId, make_message("evt.layer.visibility",
        json{ {"projectId", projectId},
              {"layerId", layerId},
              {"visible", visible},
              {"userId", session->userId},
              {"username", session->username} }
    ), session->id);

    send_to_session(session, make_message("res.layer.visibility",
        json{ {"ok", true}, {"layerId", layerId}, {"serverSeq", seq} }, reqId));
    continue;
}

// ----------------------------------------------------------------
// LAYER BITMAP REPLACE
// ----------------------------------------------------------------
if (type == "req.layer.bitmap.replace") {
    std::string projectId;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (!can_edit_project_content(session, projectId, reqId)) {
        continue;
    }

    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{ {"code","ERR_NO_PROJECT"},
                  {"message","Rejoignez un projet d'abord"} }, reqId));
        continue;
    }

    std::string layerId = payload.value("layerId", "");
    std::string imagePngBase64 = payload.value("imagePngBase64", "");
    if (layerId.empty() || imagePngBase64.empty()) {
        send_to_session(session, make_message("err.layer",
            json{ {"code","ERR_INVALID_PAYLOAD"},
                  {"message","layerId ou imagePngBase64 manquant"} }, reqId));
        continue;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    std::string timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    g_db->save_event(projectId, layerId, "layer.bitmap.replace", payload.dump(), seq, timestamp);

    broadcast_to_room(projectId, make_message("evt.layer.bitmap.replaced",
        json{ {"projectId", projectId},
              {"serverSeq", seq},
              {"userId", session->userId},
              {"username", session->username},
              {"bitmap", payload} }
    ), session->id);

    send_to_session(session, make_message("res.layer.bitmap.replaced",
        json{ {"ok", true}, {"layerId", layerId}, {"serverSeq", seq} }, reqId));
    continue;
}

// ----------------------------------------------------------------
// LOCK LAYER
// ----------------------------------------------------------------
if (type == "req.layer.lock") {
    std::string projectId;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (!can_edit_project_content(session, projectId, reqId)) {
        continue;
    }

    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{{"code","ERR_NO_PROJECT"},{"message","Rejoignez un projet d'abord"}}, reqId));
        continue;
    }

    // Vérification du rôle : les viewers ne peuvent pas verrouiller
    std::string role = g_db->get_user_role_in_project(std::stoi(projectId), session->userId);
    if (role == "viewer" || role.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{{"code","ERR_UNAUTHORIZED"},{"message","Les spectateurs ne peuvent pas verrouiller de couche"}}, reqId));
        continue;
    }

    std::string layerId = payload.value("layerId", "");
    if (layerId.empty()) {
        send_to_session(session, make_message("err.layer",
            json{{"code","ERR_INVALID_PAYLOAD"},{"message","layerId manquant"}}, reqId));
        continue;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    std::string   timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    json lockPayload = {
        {"layerId",  layerId},
        {"userId",   session->userId},
        {"username", session->username}
    };
    g_db->save_event(projectId, layerId, "layer.lock", lockPayload.dump(), seq, timestamp);

    // Broadcast à tous les clients du projet (y compris l'émetteur pour confirmation)
    std::string broadcastMsg = make_message("evt.layer.locked",
        json{{"projectId", projectId},
            {"layerId",   layerId},
            {"userId",    session->userId},
            {"username",  session->username},
            {"serverSeq", seq}});

    send_to_session(session, broadcastMsg); // confirmation à l'émetteur
    broadcast_to_room(projectId, broadcastMsg, session->id);

    std::string layerName = payload.value("layerName", "");
    std::string layerLabel = layerName.empty() ? layerId : layerName;

    publish_chat_notification(
        std::stoi(projectId),
        session->username + " a verrouillé la couche " + layerLabel + "."
    );

    std::cout << "Layer locked (layerId=" << layerId
            << ") by user=" << session->username << "\n";
    continue;
}

// ----------------------------------------------------------------
// UNLOCK LAYER
// ----------------------------------------------------------------
if (type == "req.layer.unlock") {
    std::string projectId;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (!can_edit_project_content(session, projectId, reqId)) {
        continue;
    }

    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{{"code","ERR_NO_PROJECT"},{"message","Rejoignez un projet d'abord"}}, reqId));
        continue;
    }

    std::string layerId = payload.value("layerId", "");
    if (layerId.empty()) {
        send_to_session(session, make_message("err.layer",
            json{{"code","ERR_INVALID_PAYLOAD"},{"message","layerId manquant"}}, reqId));
        continue;
    }

    // Les owners peuvent forcer le déverrou, les editors/autres seulement leur propre verrou
    std::string role = g_db->get_user_role_in_project(std::stoi(projectId), session->userId);
    bool forceUnlock = (role == "owner");

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    std::string   timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    // On passe userId pour que le client puisse vérifier côté client aussi
    json unlockPayload = {
        {"layerId",     layerId},
        {"userId",      session->userId},
        {"forceUnlock", forceUnlock}
    };
    g_db->save_event(projectId, layerId, "layer.unlock", unlockPayload.dump(), seq, timestamp);

    std::string broadcastMsg = make_message("evt.layer.unlocked",
        json{{"projectId",   projectId},
            {"layerId",     layerId},
            {"userId",      session->userId},
            {"forceUnlock", forceUnlock},
            {"serverSeq",   seq}});

    send_to_session(session, broadcastMsg);
    broadcast_to_room(projectId, broadcastMsg, session->id);

    std::cout << "Layer unlocked (layerId=" << layerId
            << ") by user=" << session->username
            << (forceUnlock ? " [FORCED]" : "") << "\n";
    continue;
}


// ----------------------------------------------------------------
// PROJECT SPRITES SYNC
// ----------------------------------------------------------------
if (type == "req.project.sprites.sync") {
    std::string projectId;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (!can_edit_project_content(session, projectId, reqId)) {
        continue;
    }

    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{ {"code","ERR_NO_PROJECT"},
                  {"message","Rejoignez un projet d'abord"} }, reqId));
        continue;
    }

    const bool hasSprites = payload.contains("sprites") && payload["sprites"].is_array();
    if (!hasSprites) {
        send_to_session(session, make_message("err.invalid_payload",
            json{ {"code","ERR_INVALID_PAYLOAD"},
                  {"message","payload.sprites manquant ou invalide"} }, reqId));
        continue;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    std::string timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    const std::string pseudoLayerId = "__project_sprites__";
    g_db->save_event(projectId, pseudoLayerId, "project.sprites.sync", payload.dump(), seq, timestamp);

    broadcast_to_room(projectId, make_message("evt.project.sprites.synced",
        json{ {"projectId", projectId},
              {"serverSeq", seq},
              {"userId", session->userId},
              {"username", session->username},
              {"library", payload} }
    ), session->id);

    send_to_session(session, make_message("res.project.sprites.synced",
        json{ {"ok", true}, {"serverSeq", seq} }, reqId));
    continue;
}
// ----------------------------------------------------------------
// LAYER RENAME
// ----------------------------------------------------------------
if (type == "req.layer.rename") {
    std::string projectId;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (!can_edit_project_content(session, projectId, reqId)) {
        continue;
    }

    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{ {"code","ERR_NO_PROJECT"},
                    {"message","Rejoignez un projet d'abord"} }, reqId));
        continue;
    }

    std::string layerId = payload.value("layerId", "");
    std::string newName = payload.value("name", "");

    if (layerId.empty() || newName.empty()) {
        send_to_session(session, make_message("err.layer",
            json{ {"code","ERR_INVALID_PAYLOAD"},
                    {"message","layerId ou name manquant"} }, reqId));
        continue;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    std::string   timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    g_db->save_event(projectId, layerId, "layer.rename", payload.dump(), seq, timestamp);

    broadcast_to_room(projectId, make_message("evt.layer.renamed",
        json{ {"projectId", projectId},
                {"layerId",   layerId},
                {"name",      newName},
                {"userId",    session->userId},
                {"username",  session->username} }
    ), session->id);

    send_to_session(session, make_message("res.layer.renamed",
        json{ {"ok", true}, {"layerId", layerId}, {"serverSeq", seq} }, reqId));

    std::cout << "Layer renamed (layerId=" << layerId
                << ", name=" << newName
                << ") project=" << projectId << "\n";
    continue;
}
// ----------------------------------------------------------------
// PIXEL BRUSH STROKE
// ----------------------------------------------------------------
if (type == "req.pixel.brush.stroke") {
    std::string projectId;
    // std::string projectRole = g_db->get_user_role_in_project(std::stoi(projectId), session->userId);
    // if (!can_edit_project_content(projectRole)) {
    //     send_to_session(session, make_message("err.operation_failed", json{{"code","ERR_UNAUTHORIZED"},{"message","Vous n'avez pas le droit de modifier ce projet"}}, reqId));
    //     continue;
    // }
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (!can_edit_project_content(session, projectId, reqId)) {
        continue;
    }
    
    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{ {"code","ERR_NO_PROJECT"},
                  {"message","Rejoignez un projet d'abord"} }, reqId));
        continue;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    std::string   timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    std::string layerId = payload.value("layerId", "default_layer");
    g_db->save_event(projectId, layerId, "pixel.brush.stroke", payload.dump(), seq, timestamp);

    broadcast_to_room(projectId, make_message("evt.pixel.stroke.applied",
        json{ {"projectId",  projectId},
              {"serverSeq",  seq},
              {"fromConnId", session->id},
              {"userId",     session->userId},
              {"stroke",     payload} }
    ), session->id);

    send_to_session(session, make_message("res.pixel.stroke.accepted",
        json{ {"ok", true}, {"serverSeq", seq} }, reqId));

    std::cout << "Saved stroke (seq=" << seq << ") project=" << projectId << "\n";
    continue;
}

// ----------------------------------------------------------------
// OBJECT SPRITE PLACE
// ----------------------------------------------------------------

if (type == "req.object.sprite.place") {
    std::string projectId;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (!can_edit_project_content(session, projectId, reqId)) {
        continue;
    }
    
    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{ {"code","ERR_NO_PROJECT"},
                  {"message","Rejoignez un projet d'abord"} }, reqId));
        continue;
    }

    std::string layerId = payload.value("layerId", "");
    int spriteIndex = payload.value("spriteIndex", -1);

    std::string imagePngBase64 = payload.value("imagePngBase64", "");
    const bool hasSpriteIndex = (spriteIndex >= 0);
    const bool hasInlineImage = !imagePngBase64.empty();
    if (layerId.empty() || (!hasSpriteIndex && !hasInlineImage)) {
        send_to_session(session, make_message("err.invalid_payload",
            json{ {"code","ERR_INVALID_PAYLOAD"},
                  {"message","layerId ou manquant ou sprite absent (spriteIndex/imagePngBase64)"} }, reqId));
        continue;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    std::string   timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    g_db->save_event(projectId, layerId, "object.sprite.place", payload.dump(), seq, timestamp);

    broadcast_to_room(projectId, make_message("evt.object.sprite.placed",
        json{ {"projectId",  projectId},
              {"serverSeq",  seq},
              {"fromConnId", session->id},
              {"userId",     session->userId},
              {"sprite",     payload} }
    ), session->id);

    send_to_session(session, make_message("res.object.sprite.accepted",
        json{ {"ok", true}, {"serverSeq", seq} }, reqId));

    std::cout << "Saved object sprite placement (seq=" << seq
              << ") project=" << projectId << "\n";
    continue;
}

// ----------------------------------------------------------------
// OBJECT SELECTION MOVE
// ----------------------------------------------------------------
if (type == "req.object.selection.move") {
    std::string projectId;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (!can_edit_project_content(session, projectId, reqId)) {
        continue;
    }
    
    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{ {"code","ERR_NO_PROJECT"},
                  {"message","Rejoignez un projet d'abord"} }, reqId));
        continue;
    }

    std::string layerId = payload.value("layerId", "");
    bool hasObjectIds = payload.contains("objectIds") && payload["objectIds"].is_array();
    bool hasDx = payload.contains("dx") && payload["dx"].is_number_integer();
    bool hasDy = payload.contains("dy") && payload["dy"].is_number_integer();

    if (layerId.empty() || !hasObjectIds || !hasDx || !hasDy) {
        send_to_session(session, make_message("err.invalid_payload",
            json{ {"code","ERR_INVALID_PAYLOAD"},
                  {"message","layerId, objectIds, dx ou dy manquant"} }, reqId));
        continue;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    std::string   timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    g_db->save_event(projectId, layerId, "object.selection.move", payload.dump(), seq, timestamp);

    broadcast_to_room(projectId, make_message("evt.object.selection.moved",
        json{ {"projectId",  projectId},
              {"serverSeq",  seq},
              {"fromConnId", session->id},
              {"userId",     session->userId},
              {"move",       payload} }
    ), session->id);

    send_to_session(session, make_message("res.object.selection.moved",
        json{ {"ok", true}, {"serverSeq", seq} }, reqId));

    std::cout << "Saved object selection move (seq=" << seq
              << ") project=" << projectId << "\n";
    continue;
}

// ----------------------------------------------------------------
// OBJECT SELECTION DELETE
// ----------------------------------------------------------------
if (type == "req.object.selection.delete") {
    std::string projectId;

    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (!can_edit_project_content(session, projectId, reqId)) {
        continue;
    }
    
    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{ {"code","ERR_NO_PROJECT"},
                  {"message","Rejoignez un projet d'abord"} }, reqId));
        continue;
    }

    std::string layerId = payload.value("layerId", "");
    const bool hasObjectIds = payload.contains("objectIds") && payload["objectIds"].is_array() && !payload["objectIds"].empty();

    if (layerId.empty() || !hasObjectIds) {
        send_to_session(session, make_message("err.invalid_payload",
            json{ {"code","ERR_INVALID_PAYLOAD"},
                  {"message","layerId ou objectIds manquant"} }, reqId));
        continue;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    std::string   timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    g_db->save_event(projectId, layerId, "object.selection.delete", payload.dump(), seq, timestamp);

    broadcast_to_room(projectId, make_message("evt.object.selection.deleted",
        json{ {"projectId",  projectId},
              {"serverSeq",  seq},
              {"fromConnId", session->id},
              {"userId",     session->userId},
              {"deletion",   payload} }
    ), session->id);

    send_to_session(session, make_message("res.object.selection.deleted",
        json{ {"ok", true}, {"serverSeq", seq} }, reqId));

    std::cout << "Saved object selection delete (seq=" << seq
              << ") project=" << projectId << "\n";
    continue;
}

// ----------------------------------------------------------------
// OBJECT SELECTION ROTATE
// ----------------------------------------------------------------
if (type == "req.object.selection.rotate") {
    std::string projectId;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{ {"code","ERR_NO_PROJECT"},
                  {"message","Rejoignez un projet d'abord"} }, reqId));
        continue;
    }

    std::string layerId = payload.value("layerId", "");
    bool hasObjectIds = payload.contains("objectIds") && payload["objectIds"].is_array();
    bool hasAngleDelta = payload.contains("angleDelta") && payload["angleDelta"].is_number();

    if (layerId.empty() || !hasObjectIds || !hasAngleDelta) {
        send_to_session(session, make_message("err.invalid_payload",
            json{ {"code","ERR_INVALID_PAYLOAD"},
                  {"message","layerId, objectIds ou angleDelta manquant"} }, reqId));
        continue;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    std::string   timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    g_db->save_event(projectId, layerId, "object.selection.rotate", payload.dump(), seq, timestamp);

    broadcast_to_room(projectId, make_message("evt.object.selection.rotated",
        json{ {"projectId",  projectId},
              {"serverSeq",  seq},
              {"fromConnId", session->id},
              {"userId",     session->userId},
              {"rotate",     payload} }
    ), session->id);

    send_to_session(session, make_message("res.object.selection.rotated",
        json{ {"ok", true}, {"serverSeq", seq} }, reqId));

    std::cout << "Saved object selection rotate (seq=" << seq
              << ") project=" << projectId << "\n";
    continue;
}

// ----------------------------------------------------------------
// OBJECT SELECTION SCALE
// ----------------------------------------------------------------
if (type == "req.object.selection.scale") {
    std::string projectId;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{ {"code","ERR_NO_PROJECT"},
                  {"message","Rejoignez un projet d'abord"} }, reqId));
        continue;
    }

    std::string layerId = payload.value("layerId", "");
    bool hasObjectIds = payload.contains("objectIds") && payload["objectIds"].is_array();
    bool hasScaleFactor = payload.contains("scaleFactor") && payload["scaleFactor"].is_number();

    if (layerId.empty() || !hasObjectIds || !hasScaleFactor) {
        send_to_session(session, make_message("err.invalid_payload",
            json{ {"code","ERR_INVALID_PAYLOAD"},
                  {"message","layerId, objectIds ou scaleFactor manquant"} }, reqId));
        continue;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    std::string   timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    g_db->save_event(projectId, layerId, "object.selection.scale", payload.dump(), seq, timestamp);

    broadcast_to_room(projectId, make_message("evt.object.selection.scaled",
        json{ {"projectId",  projectId},
              {"serverSeq",  seq},
              {"fromConnId", session->id},
              {"userId",     session->userId},
              {"scale",      payload} }
    ), session->id);

    send_to_session(session, make_message("res.object.selection.scaled",
        json{ {"ok", true}, {"serverSeq", seq} }, reqId));

    std::cout << "Saved object selection scale (seq=" << seq
              << ") project=" << projectId << "\n";
    continue;
}


// ----------------------------------------------------------------
// PROJECT UNDO
// ----------------------------------------------------------------
if (type == "req.project.undo") {
    std::string projectId;
    {
        std::lock_guard<std::mutex> lk(g_stateMutex);
        projectId = session->currentProjectId;
    }

    if (!can_edit_project_content(session, projectId, reqId)) {
        continue;
    }
    
    if (projectId.empty()) {
        send_to_session(session, make_message("err.operation_failed",
            json{{"code","ERR_NO_PROJECT"},
                 {"message","Rejoignez un projet d'abord"}}, reqId));
        continue;
    }

    const auto history = g_db->load_events(projectId);
    std::unordered_set<std::string> alreadyUndoneTxnIds;
    for (const auto& evt : history) {
        if (!evt.contains("payload") || !evt["payload"].is_object()) {
            continue;
        }

        const json& evtPayload = evt["payload"];
        if (evtPayload.value("_generatedByUndo", false)) {
            const std::string undoOfTxnId = payload_string_value(evtPayload, "_undoOfTxnId");
            if (!undoOfTxnId.empty()) {
                alreadyUndoneTxnIds.insert(undoOfTxnId);
            }
        }
    }

    std::string targetTxnId;
    for (auto it = history.rbegin(); it != history.rend(); ++it) {
        if (!it->contains("payload") || !(*it)["payload"].is_object()) {
            continue;
        }

        const json& evtPayload = (*it)["payload"];
        if (evtPayload.value("_generatedByUndo", false)) {
            continue;
        }

        const std::string txnId = payload_string_value(evtPayload, "_txnId");
        if (txnId.empty()) {
            continue;
        }

        if (alreadyUndoneTxnIds.find(txnId) != alreadyUndoneTxnIds.end()) {
            continue;
        }

        targetTxnId = txnId;
        break;
    }

    if (targetTxnId.empty()) {
        send_to_session(session, make_message("err.project.undo",
            json{{"code","ERR_NOTHING_TO_UNDO"},
                 {"message","Aucune action annulable trouvée"}}, reqId));
        continue;
    }

    std::vector<json> transactionEvents;
    for (const auto& evt : history) {
        if (!evt.contains("payload") || !evt["payload"].is_object()) {
            continue;
        }

        const json& evtPayload = evt["payload"];
        if (evtPayload.value("_generatedByUndo", false)) {
            continue;
        }

        if (payload_string_value(evtPayload, "_txnId") == targetTxnId) {
            transactionEvents.push_back(evt);
        }
    }

    if (transactionEvents.empty()) {
        send_to_session(session, make_message("err.project.undo",
            json{{"code","ERR_NOTHING_TO_UNDO"},
                 {"message","Transaction introuvable"}}, reqId));
        continue;
    }

    const std::string undoTxnId = make_undo_txn_id(session->id);
    std::size_t generatedEvents = 0;

    for (auto evtIt = transactionEvents.rbegin(); evtIt != transactionEvents.rend(); ++evtIt) {
        const json& evtPayload = (*evtIt)["payload"];
        if (!evtPayload.contains("_undo") || !evtPayload["_undo"].is_array()) {
            continue;
        }

        for (const auto& cmdValue : evtPayload["_undo"]) {
            if (!cmdValue.is_object()) {
                continue;
            }

            const std::string inverseType = cmdValue.value("type", "");
            if (inverseType.empty() || !cmdValue.contains("payload") || !cmdValue["payload"].is_object()) {
                continue;
            }

            json inversePayload = cmdValue["payload"];
            inversePayload["_generatedByUndo"] = true;
            inversePayload["_undoOfTxnId"] = targetTxnId;
            inversePayload["_txnId"] = undoTxnId;

            if (save_and_broadcast_event(projectId, inverseType, inversePayload, session, 0)) {
                ++generatedEvents;
            }
        }
    }

    if (generatedEvents == 0) {
        send_to_session(session, make_message("err.project.undo",
            json{{"code","ERR_NOTHING_TO_UNDO"},
                 {"message","La dernière action ne contient pas d'inverse exploitable"}}, reqId));
        continue;
    }

    send_to_session(session, make_message("res.project.undo",
        json{{"ok", true},
             {"undoneTxnId", targetTxnId},
             {"generatedEvents", generatedEvents}}, reqId));
    continue;
}
        return false;
    } while (false);

    return true;
}

bool can_edit_project_content(std::shared_ptr<Session> session, const std::string& projectId, const json& reqId) {
    if (!session) {
        return false;
    }

    if (projectId.empty()) {
        send_to_session(session, make_message(
            "err.operation_failed",
            json{
                {"code", "ERR_NO_PROJECT"},
                {"message", "Rejoignez un projet d'abord"}
            },
            reqId
        ));
        return false;
    }

    int projectId_int = 0;
    try {
        projectId_int = std::stoi(projectId);
    } catch (...) {
        send_to_session(session, make_message(
            "err.operation_failed",
            json{
                {"code", "ERR_INVALID_PROJECT"},
                {"message", "projectId invalide"}
            },
            reqId
        ));
        return false;
    }

    std::string role = g_db->get_user_role_in_project(projectId_int, session->userId);

    if (role == "owner" || role == "editor") {
        return true;
    }

    send_to_session(session, make_message(
        "err.operation_failed",
        json{
            {"code", "ERR_UNAUTHORIZED"},
            {"message", "Vous n'avez pas le droit de modifier ce projet"}
        },
        reqId
    ));
    return false;
}