#include <gtest/gtest.h>

#include "permission_management.hpp"

TEST(PermissionsTest, OwnerHasAllProjectPermissions) {
    EXPECT_TRUE(Permissions::canRename(ProjectRole::Owner));
    EXPECT_TRUE(Permissions::canDelete(ProjectRole::Owner));
    EXPECT_TRUE(Permissions::canShare(ProjectRole::Owner));
    EXPECT_TRUE(Permissions::canExport(ProjectRole::Owner));
    EXPECT_TRUE(Permissions::canDuplicateProject(ProjectRole::Owner));
    EXPECT_TRUE(Permissions::canManagePermissions(ProjectRole::Owner));
    EXPECT_TRUE(Permissions::canEditProject(ProjectRole::Owner));
}

TEST(PermissionsTest, EditorHasExpectedIntermediatePermissions) {
    EXPECT_TRUE(Permissions::canRename(ProjectRole::Editor));
    EXPECT_FALSE(Permissions::canDelete(ProjectRole::Editor));
    EXPECT_TRUE(Permissions::canShare(ProjectRole::Editor));
    EXPECT_TRUE(Permissions::canExport(ProjectRole::Editor));
    EXPECT_TRUE(Permissions::canDuplicateProject(ProjectRole::Editor));
    EXPECT_FALSE(Permissions::canManagePermissions(ProjectRole::Editor));
    EXPECT_TRUE(Permissions::canEditProject(ProjectRole::Editor));
}

TEST(PermissionsTest, ViewerIsReadMostly) {
    EXPECT_FALSE(Permissions::canRename(ProjectRole::Viewer));
    EXPECT_FALSE(Permissions::canDelete(ProjectRole::Viewer));
    EXPECT_TRUE(Permissions::canShare(ProjectRole::Viewer));
    EXPECT_TRUE(Permissions::canExport(ProjectRole::Viewer));
    EXPECT_TRUE(Permissions::canDuplicateProject(ProjectRole::Viewer));
    EXPECT_FALSE(Permissions::canManagePermissions(ProjectRole::Viewer));
    EXPECT_FALSE(Permissions::canEditProject(ProjectRole::Viewer));
}
