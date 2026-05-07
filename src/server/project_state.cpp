#include "project_state.h"
#include "server_context.h"
#include "database_manager.h"
#include "server_utils.h"
#include "session_manager.h"

std::shared_ptr<ProjectState> get_project_state(const std::string& projectId) {
    std::lock_guard<std::mutex> lk(g_projectsMutex);
    auto it = g_projects.find(projectId);
    if (it != g_projects.end()) return it->second;
    auto ps = std::make_shared<ProjectState>();
    ps->serverSeq = g_db->get_max_server_seq(projectId);
    g_projects[projectId] = ps;
    std::cout << "Restored project " << projectId << " with serverSeq=" << ps->serverSeq << "\n";
    return ps;
}

std::string payload_string_value(const json& payload, const char* key) {
    if (!payload.is_object() || !payload.contains(key)) return {};
    const json& value = payload.at(key);
    if (value.is_string()) return value.get<std::string>();
    if (value.is_number_integer()) return std::to_string(value.get<long long>());
    if (value.is_number_unsigned()) return std::to_string(value.get<unsigned long long>());
    return {};
}

std::string infer_layer_id_from_payload(const json& payload) {
    return payload_string_value(payload, "layerId");
}

std::string broadcast_type_for_event(const std::string& eventType) {
    if (eventType == "layer.create") return "evt.layer.created";
    if (eventType == "layer.delete") return "evt.layer.deleted";
    if (eventType == "layer.priority") return "evt.layer.priority";
    if (eventType == "layer.offset") return "evt.layer.offset";
    if (eventType == "layer.visibility") return "evt.layer.visibility";
    if (eventType == "layer.bitmap.replace") return "evt.layer.bitmap.replaced";
    if (eventType == "layer.bitmap.patch.replace") return "evt.layer.bitmap.patch.replaced";
    if (eventType == "pixel.brush.stroke") return "evt.pixel.stroke.applied";
    if (eventType == "object.sprite.place") return "evt.object.sprite.placed";
    if (eventType == "object.selection.move") return "evt.object.selection.moved";
    if (eventType == "object.selection.delete") return "evt.object.selection.deleted";
    return {};
}

json build_broadcast_payload_for_event(const std::string& projectId,
                                              const std::string& eventType,
                                              const json& payload,
                                              std::uint64_t seq,
                                              const std::shared_ptr<Session>& session) {
    const std::string layerId = infer_layer_id_from_payload(payload);

    if (eventType == "layer.create") {
        return json{{"projectId", projectId},
                    {"layerId", layerId},
                    {"name", payload.contains("name") ? payload.at("name") : json("")},
                    {"layerType", payload.contains("layerType") ? payload.at("layerType") : json("pixel")},
                    {"userId", session->userId},
                    {"username", session->username},
                    {"serverSeq", seq}};
    }
    if (eventType == "layer.delete") {
        return json{{"projectId", projectId},
                    {"layerId", layerId},
                    {"userId", session->userId},
                    {"username", session->username},
                    {"serverSeq", seq}};
    }
    if (eventType == "layer.priority") {
        return json{{"projectId", projectId},
                    {"layerId", layerId},
                    {"newIndex", payload.value("newIndex", -1)},
                    {"userId", session->userId},
                    {"username", session->username},
                    {"serverSeq", seq}};
    }
    if (eventType == "layer.offset") {
        return json{{"projectId", projectId},
                    {"layerId", layerId},
                    {"dx", payload.value("dx", 0)},
                    {"dy", payload.value("dy", 0)},
                    {"userId", session->userId},
                    {"username", session->username},
                    {"serverSeq", seq}};
    }
    if (eventType == "layer.visibility") {
        return json{{"projectId", projectId},
                    {"layerId", layerId},
                    {"visible", payload.value("visible", true)},
                    {"userId", session->userId},
                    {"username", session->username},
                    {"serverSeq", seq}};
    }
    if (eventType == "layer.bitmap.replace") {
        return json{{"projectId", projectId},
                    {"serverSeq", seq},
                    {"userId", session->userId},
                    {"username", session->username},
                    {"bitmap", payload}};
    }
    if (eventType == "layer.bitmap.patch.replace") {
        return json{{"projectId", projectId},
                    {"serverSeq", seq},
                    {"userId", session->userId},
                    {"username", session->username},
                    {"patch", payload}};
    }
    if (eventType == "pixel.brush.stroke") {
        return json{{"projectId", projectId},
                    {"serverSeq", seq},
                    {"fromConnId", session->id},
                    {"userId", session->userId},
                    {"stroke", payload}};
    }
    if (eventType == "object.sprite.place") {
        return json{{"projectId", projectId},
                    {"serverSeq", seq},
                    {"fromConnId", session->id},
                    {"userId", session->userId},
                    {"sprite", payload}};
    }
    if (eventType == "object.selection.move") {
        return json{{"projectId", projectId},
                    {"serverSeq", seq},
                    {"fromConnId", session->id},
                    {"userId", session->userId},
                    {"move", payload}};
    }
    if (eventType == "object.selection.delete") {
        return json{{"projectId", projectId},
                    {"serverSeq", seq},
                    {"fromConnId", session->id},
                    {"userId", session->userId},
                    {"deletion", payload}};
    }

    return payload;
}

bool save_and_broadcast_event(const std::string& projectId,
                                     const std::string& eventType,
                                     const json& payload,
                                     const std::shared_ptr<Session>& session,
                                     ConnId exceptId,
                                     std::uint64_t* outSeq) {
    if (projectId.empty() || !session) {
        return false;
    }

    auto ps = get_project_state(projectId);
    std::uint64_t seq = 0;
    const std::string timestamp = current_timestamp_iso8601();
    {
        std::lock_guard<std::mutex> lk(ps->mtx);
        ps->serverSeq += 1;
        seq = ps->serverSeq;
    }

    g_db->save_event(projectId,
                     infer_layer_id_from_payload(payload),
                     eventType,
                     payload.dump(),
                     seq,
                     timestamp);

    const std::string broadcastType = broadcast_type_for_event(eventType);
    if (!broadcastType.empty()) {
        broadcast_to_room(projectId,
                          make_message(broadcastType.c_str(),
                                       build_broadcast_payload_for_event(projectId, eventType, payload, seq, session)),
                          exceptId);
    }

    if (outSeq) {
        *outSeq = seq;
    }
    return true;
}

std::string make_undo_txn_id(ConnId connId) {
    const auto micros = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    return "undo-" + std::to_string(connId) + "-" + std::to_string(micros);
}

std::atomic<bool> g_autosave_running{ true };

void autosave_thread() {
    std::cout << " Autosave thread started (every 60 seconds)\n";
    while (g_autosave_running) {
        std::this_thread::sleep_for(std::chrono::seconds(60));
        if (!g_autosave_running) break;

        std::lock_guard<std::mutex> lk(g_projectsMutex);
        for (const auto& [projectId, ps] : g_projects) {
            int count = g_db->count_events(projectId);
            std::cout << " Autosave: project " << projectId
                      << " has " << count << " events"
                      << " (currentSeq=" << ps->serverSeq << ")\n";
        }
    }
    std::cout << "Autosave thread stopped\n";
}
