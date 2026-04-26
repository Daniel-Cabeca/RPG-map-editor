#include <gtest/gtest.h>

#include "server/drawing_handlers.h"
#include "server/database_manager.h"
#include "server/server_context.h"
#include "server/project_state.h"

#include <boost/asio/io_context.hpp>

#include <chrono>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace {

fs::path makeUniqueTempPath() {
    const auto suffix = std::to_string(
        std::chrono::high_resolution_clock::now().time_since_epoch().count());
    return fs::temp_directory_path() / ("drawing_handlers_tests_" + suffix);
}

class DrawingHandlersTest : public ::testing::Test {
protected:
    fs::path tempDir;
    fs::path dbPath;
    boost::asio::io_context ioContext;

    void SetUp() override {
        tempDir = makeUniqueTempPath();
        dbPath = tempDir / "project_data.sqlite";
        fs::create_directories(tempDir);

        resetGlobalServerState();
        g_db = std::make_unique<DatabaseManager>(dbPath.string());
    }

    void TearDown() override {
        resetGlobalServerState();

        std::error_code ec;
        fs::remove_all(tempDir, ec);
    }

    static void resetGlobalServerState() {
        {
            std::lock_guard<std::mutex> lk(g_stateMutex);
            g_rooms.clear();
            g_sessions.clear();
        }

        {
            std::lock_guard<std::mutex> lk(g_projectsMutex);
            g_projects.clear();
        }

        g_db.reset();
    }

    std::shared_ptr<Session> makeAuthenticatedSession(int userId,
                                                       std::string username,
                                                       std::string projectId) {
        auto session = std::make_shared<Session>(tcp::socket(ioContext));
        session->id = static_cast<ConnId>(1000 + userId);
        session->isAuthenticated = true;
        session->userId = userId;
        session->username = std::move(username);
        session->currentProjectId = std::move(projectId);

        std::lock_guard<std::mutex> lk(g_stateMutex);
        g_sessions[session->id] = session;
        if (!session->currentProjectId.empty()) {
            g_rooms[session->currentProjectId].insert(session->id);
        }

        return session;
    }

    std::pair<int, int> createOwnerAndProject() {
        const int ownerId = g_db->signup_user("owner", "secret");
        EXPECT_GT(ownerId, 0);

        const int projectId = g_db->create_project("Carte RPG", ownerId,
                                                   800, 600,
                                                   1, 1, 1.0);
        EXPECT_GT(projectId, 0);

        return {ownerId, projectId};
    }
};

} // namespace

TEST_F(DrawingHandlersTest, LayerCreateUsesCurrentProjectIdBeforeCheckingPermissions) {
    const auto [ownerId, projectId] = createOwnerAndProject();
    ASSERT_GT(ownerId, 0);
    ASSERT_GT(projectId, 0);

    const std::string projectIdText = std::to_string(projectId);
    auto session = makeAuthenticatedSession(ownerId, "owner", projectIdText);

    const json payload = {
        {"layerId", "object-layer-1"},
        {"name", "Objets"},
        {"layerType", "object"}
    };

    EXPECT_TRUE(handle_drawing_request(session,
                                       "req.layer.create",
                                       payload,
                                       "req-layer-create"));

    const auto events = g_db->load_events(projectIdText);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events.front().at("type"), "layer.create");
    EXPECT_EQ(events.front().at("serverSeq"), 1);
    EXPECT_EQ(events.front().at("payload").at("layerId"), "object-layer-1");
    EXPECT_EQ(events.front().at("payload").at("name"), "Objets");
    EXPECT_EQ(events.front().at("payload").at("layerType"), "object");
}

TEST_F(DrawingHandlersTest, ObjectLayerCreationAndSpritePlacementArePersistedInOrder) {
    const auto [ownerId, projectId] = createOwnerAndProject();
    ASSERT_GT(ownerId, 0);
    ASSERT_GT(projectId, 0);

    const std::string projectIdText = std::to_string(projectId);
    auto session = makeAuthenticatedSession(ownerId, "owner", projectIdText);

    const json layerPayload = {
        {"layerId", "object-layer-1"},
        {"name", "Objets"},
        {"layerType", "object"}
    };
    const json spritePayload = {
        {"layerId", "object-layer-1"},
        {"objectId", "tree-1"},
        {"spriteIndex", 0},
        {"x", 128.0},
        {"y", 96.0},
        {"width", 24.0},
        {"height", 24.0},
        {"rotation", 0.0}
    };

    ASSERT_TRUE(handle_drawing_request(session,
                                       "req.layer.create",
                                       layerPayload,
                                       "req-layer-create"));
    ASSERT_TRUE(handle_drawing_request(session,
                                       "req.object.sprite.place",
                                       spritePayload,
                                       "req-sprite-place"));

    const auto events = g_db->load_events(projectIdText);
    ASSERT_EQ(events.size(), 2u);

    EXPECT_EQ(events[0].at("type"), "layer.create");
    EXPECT_EQ(events[0].at("serverSeq"), 1);
    EXPECT_EQ(events[0].at("payload").at("layerId"), "object-layer-1");
    EXPECT_EQ(events[0].at("payload").at("layerType"), "object");

    EXPECT_EQ(events[1].at("type"), "object.sprite.place");
    EXPECT_EQ(events[1].at("serverSeq"), 2);
    EXPECT_EQ(events[1].at("payload").at("layerId"), "object-layer-1");
    EXPECT_EQ(events[1].at("payload").at("objectId"), "tree-1");
    EXPECT_EQ(events[1].at("payload").at("spriteIndex"), 0);

    EXPECT_EQ(g_db->get_max_server_seq(projectIdText), 2u);
}

TEST_F(DrawingHandlersTest, MissingCurrentProjectIdDoesNotThrowOrPersistLayerCreation) {
    const auto [ownerId, projectId] = createOwnerAndProject();
    ASSERT_GT(ownerId, 0);
    ASSERT_GT(projectId, 0);

    auto session = makeAuthenticatedSession(ownerId, "owner", "");

    const json payload = {
        {"layerId", "object-layer-1"},
        {"name", "Objets"},
        {"layerType", "object"}
    };

    EXPECT_NO_THROW({
        EXPECT_TRUE(handle_drawing_request(session,
                                           "req.layer.create",
                                           payload,
                                           "req-layer-create"));
    });

    EXPECT_EQ(g_db->count_events(std::to_string(projectId)), 0);
}

TEST_F(DrawingHandlersTest, ViewerCannotPersistLayerCreationOrSpritePlacement) {
    const auto [ownerId, projectId] = createOwnerAndProject();
    ASSERT_GT(ownerId, 0);
    ASSERT_GT(projectId, 0);

    const int viewerId = g_db->signup_user("viewer", "secret");
    ASSERT_GT(viewerId, 0);

    const std::string code = g_db->add_code(projectId, "viewer");
    ASSERT_EQ(code.size(), 8u);
    ASSERT_TRUE(g_db->add_project_member(viewerId, code));

    const std::string projectIdText = std::to_string(projectId);
    auto session = makeAuthenticatedSession(viewerId, "viewer", projectIdText);

    EXPECT_TRUE(handle_drawing_request(session,
                                       "req.layer.create",
                                       json{{"layerId", "object-layer-1"},
                                            {"name", "Objets"},
                                            {"layerType", "object"}},
                                       "req-layer-create"));

    EXPECT_TRUE(handle_drawing_request(session,
                                       "req.object.sprite.place",
                                       json{{"layerId", "object-layer-1"},
                                            {"objectId", "tree-1"},
                                            {"spriteIndex", 0},
                                            {"x", 128.0},
                                            {"y", 96.0}},
                                       "req-sprite-place"));

    EXPECT_EQ(g_db->count_events(projectIdText), 0);
}
