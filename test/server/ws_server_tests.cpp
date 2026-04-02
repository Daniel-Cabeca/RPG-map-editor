#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <string>

#define main ws_server_original_main_for_tests
#include "server/ws_server.cpp"
#undef main

namespace fs = std::filesystem;

namespace {

fs::path makeUniqueTempPath() {
    const auto uniqueSuffix = std::to_string(
        std::chrono::high_resolution_clock::now().time_since_epoch().count());
    return fs::temp_directory_path() / ("ws_server_tests_" + uniqueSuffix);
}

class DatabaseManagerTest : public ::testing::Test {
protected:
    fs::path tempDir;
    fs::path dbPath;

    void SetUp() override {
        tempDir = makeUniqueTempPath();
        dbPath = tempDir / "project_data.sqlite";
        fs::create_directories(tempDir);
    }

    void TearDown() override {
        std::error_code ec;
        fs::remove_all(tempDir, ec);
    }
};

} // namespace

TEST(WsServerValidationTest, UsernamePasswordAndRoleHelpersMatchProjectRules) {
    EXPECT_TRUE(validate_username("abc"));
    EXPECT_TRUE(validate_username("Player_15"));
    EXPECT_FALSE(validate_username("ab"));
    EXPECT_FALSE(validate_username("abcdefghijklmnop"));
    EXPECT_FALSE(validate_username("bad-name"));
    EXPECT_FALSE(validate_username("bad name"));

    EXPECT_TRUE(validate_password("pass"));
    EXPECT_TRUE(validate_password("s3cret!"));
    EXPECT_FALSE(validate_password("123"));
    EXPECT_FALSE(validate_password(std::string("ok\nno")));

    EXPECT_TRUE(is_valid_project_role("owner"));
    EXPECT_TRUE(is_valid_project_role("editor"));
    EXPECT_TRUE(is_valid_project_role("viewer"));
    EXPECT_FALSE(is_valid_project_role("spectator"));

    EXPECT_TRUE(can_edit_project_content("owner"));
    EXPECT_TRUE(can_edit_project_content("editor"));
    EXPECT_FALSE(can_edit_project_content("viewer"));

    EXPECT_TRUE(can_manage_permissions("owner"));
    EXPECT_FALSE(can_manage_permissions("editor"));
    EXPECT_FALSE(can_manage_permissions("viewer"));
}

TEST_F(DatabaseManagerTest, SignupAndLoginEnforceCaseInsensitiveUniqueUsernames) {
    DatabaseManager db(dbPath.string());

    const int aliceId = db.signup_user("Alice_1", "hunter2");
    ASSERT_GT(aliceId, 0);

    EXPECT_EQ(db.signup_user("ALICE_1", "otherpass"), -2);
    EXPECT_EQ(db.login_user("alice_1", "hunter2"), aliceId);
    EXPECT_EQ(db.login_user("Alice_1", "wrongpass"), -1);
}

TEST_F(DatabaseManagerTest, ProjectCreationStoresOwnerAndBaseZoneScaleMetadata) {
    DatabaseManager db(dbPath.string());

    const int ownerId = db.signup_user("owner", "secret");
    ASSERT_GT(ownerId, 0);

    const int projectId = db.create_project("Carte RPG", ownerId, 2048, 1024, 10, 5, 2.0);
    ASSERT_GT(projectId, 0);

    const ProjectMetaData metadata = db.get_project_metadata(projectId);
    EXPECT_EQ(metadata.id, projectId);
    EXPECT_EQ(metadata.name, "Carte RPG");
    EXPECT_EQ(metadata.mapWidthPx, 2048);
    EXPECT_EQ(metadata.mapHeightPx, 1024);
    EXPECT_EQ(metadata.scaleMeters, 10);
    EXPECT_EQ(metadata.scalePixels, 5);
    EXPECT_DOUBLE_EQ(metadata.metersPerPixel, 2.0);

    EXPECT_EQ(db.get_user_role_in_project(projectId, ownerId), "owner");
    EXPECT_TRUE(db.user_has_access_to_project(projectId, ownerId));
    EXPECT_EQ(db.count_project_owners(projectId), 1);

    const auto projects = db.get_project_list_for_user(ownerId);
    ASSERT_EQ(projects.size(), 1u);
    EXPECT_EQ(projects.front().id, projectId);
    EXPECT_EQ(projects.front().role, "owner");
    EXPECT_EQ(projects.front().mapWidthPx, 2048);
    EXPECT_EQ(projects.front().mapHeightPx, 1024);
    EXPECT_EQ(projects.front().scaleMeters, 10);
    EXPECT_EQ(projects.front().scalePixels, 5);
    EXPECT_DOUBLE_EQ(projects.front().metersPerPixel, 2.0);
}

TEST_F(DatabaseManagerTest, ShareCodesAreSingleUseAndGrantTheConfiguredRole) {
    DatabaseManager db(dbPath.string());

    const int ownerId = db.signup_user("owner", "secret");
    const int invitedUserId = db.signup_user("guest", "secret");
    const int otherUserId = db.signup_user("other", "secret");
    ASSERT_GT(ownerId, 0);
    ASSERT_GT(invitedUserId, 0);
    ASSERT_GT(otherUserId, 0);

    const int projectId = db.create_project("Shared", ownerId, 800, 600, 4, 2, 2.0);
    ASSERT_GT(projectId, 0);

    const std::string code = db.add_code(projectId, "viewer");
    ASSERT_EQ(code.size(), 8u);
    EXPECT_EQ(db.check_used_code(code), projectId);
    EXPECT_FALSE(db.valid_user(invitedUserId, projectId));

    ASSERT_TRUE(db.add_project_member(invitedUserId, code));
    EXPECT_EQ(db.get_user_role_in_project(projectId, invitedUserId), "viewer");
    EXPECT_TRUE(db.valid_user(invitedUserId, projectId));
    EXPECT_EQ(db.check_used_code(code), -1);

    EXPECT_FALSE(db.valid_user(otherUserId, projectId));
}

TEST_F(DatabaseManagerTest, MembershipManagementSupportsRoleUpdatesRemovalAndOwnershipTransfer) {
    DatabaseManager db(dbPath.string());

    const int ownerId = db.signup_user("owner", "secret");
    const int editorId = db.signup_user("editor", "secret");
    const int viewerId = db.signup_user("viewer", "secret");
    ASSERT_GT(ownerId, 0);
    ASSERT_GT(editorId, 0);
    ASSERT_GT(viewerId, 0);

    const int projectId = db.create_project("Team", ownerId, 640, 480, 1, 1, 1.0);
    ASSERT_GT(projectId, 0);

    const std::string editorCode = db.add_code(projectId, "editor");
    const std::string viewerCode = db.add_code(projectId, "viewer");
    ASSERT_EQ(editorCode.size(), 8u);
    ASSERT_EQ(viewerCode.size(), 8u);
    ASSERT_TRUE(db.add_project_member(editorId, editorCode));
    ASSERT_TRUE(db.add_project_member(viewerId, viewerCode));

    EXPECT_TRUE(db.verif_role(ownerId, projectId, "editor"));
    EXPECT_TRUE(db.verif_role(editorId, projectId, "viewer"));
    EXPECT_FALSE(db.verif_role(viewerId, projectId, "editor"));

    ASSERT_TRUE(db.update_project_member_role(projectId, viewerId, "editor"));
    EXPECT_EQ(db.get_user_role_in_project(projectId, viewerId), "editor");

    ASSERT_TRUE(db.transfer_project_ownership(projectId, ownerId, editorId));
    EXPECT_EQ(db.get_user_role_in_project(projectId, ownerId), "editor");
    EXPECT_EQ(db.get_user_role_in_project(projectId, editorId), "owner");
    EXPECT_EQ(db.count_project_owners(projectId), 1);

    auto members = db.get_project_members(projectId);
    ASSERT_EQ(members.size(), 3u);
    EXPECT_EQ(members.front().userId, editorId);
    EXPECT_EQ(members.front().role, "owner");

    ASSERT_TRUE(db.remove_project_member(projectId, viewerId));
    EXPECT_FALSE(db.user_has_access_to_project(projectId, viewerId));
}

TEST_F(DatabaseManagerTest, PersistedProjectsAndEventsCanBeLoadedAfterReopeningDatabase) {
    int ownerId = -1;
    int projectId = -1;

    {
        DatabaseManager db(dbPath.string());
        ownerId = db.signup_user("keeper", "secret");
        ASSERT_GT(ownerId, 0);

        projectId = db.create_project("Persistent", ownerId, 1200, 900, 6, 3, 2.0);
        ASSERT_GT(projectId, 0);

        db.save_event(std::to_string(projectId), "layer-7", "pixel.draw",
                      json{{"x", 10}, {"y", 12}, {"color", "#00ff00"}}.dump(),
                      7,
                      "2026-04-02T08:00:00Z");
    }

    {
        DatabaseManager reopened(dbPath.string());

        EXPECT_EQ(reopened.login_user("KEEPER", "secret"), ownerId);

        const auto projects = reopened.get_project_list_for_user(ownerId);
        ASSERT_EQ(projects.size(), 1u);
        EXPECT_EQ(projects.front().name, "Persistent");
        EXPECT_EQ(projects.front().role, "owner");
        EXPECT_DOUBLE_EQ(projects.front().metersPerPixel, 2.0);

        EXPECT_EQ(reopened.count_events(std::to_string(projectId)), 1);
        EXPECT_EQ(reopened.get_max_server_seq(std::to_string(projectId)), 7u);

        const auto events = reopened.load_events(std::to_string(projectId));
        ASSERT_EQ(events.size(), 1u);
        EXPECT_EQ(events.front().at("type"), "pixel.draw");
        EXPECT_EQ(events.front().at("serverSeq"), 7);
        EXPECT_EQ(events.front().at("payload").at("x"), 10);
        EXPECT_EQ(events.front().at("payload").at("color"), "#00ff00");
    }
}
