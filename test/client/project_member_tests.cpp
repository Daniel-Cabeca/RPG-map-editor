#include <gtest/gtest.h>

#include <QJsonObject>
#include <QString>

#include "project_member.hpp"

TEST(ProjectMemberRoleTest, ConvertsKnownRolesToStrings) {
    EXPECT_EQ(roleToString(ProjectRole::Owner), QString("owner"));
    EXPECT_EQ(roleToString(ProjectRole::Editor), QString("editor"));
    EXPECT_EQ(roleToString(ProjectRole::Viewer), QString("viewer"));
}

TEST(ProjectMemberRoleTest, ConvertsUnknownRoleToFallbackString) {
    EXPECT_EQ(roleToString(ProjectRole::Unknown), QString("unknown"));
}

TEST(ProjectMemberRoleTest, ParsesRoleStringsCaseInsensitively) {
    EXPECT_EQ(roleFromString(" owner "), ProjectRole::Owner);
    EXPECT_EQ(roleFromString("EDITOR"), ProjectRole::Editor);
    EXPECT_EQ(roleFromString("Viewer"), ProjectRole::Viewer);
}

TEST(ProjectMemberRoleTest, RejectsInvalidRoleStrings) {
    EXPECT_EQ(roleFromString("admin"), ProjectRole::Unknown);
    EXPECT_EQ(roleFromString(""), ProjectRole::Unknown);
}

TEST(ProjectMemberJsonTest, SerializesToJson) {
    ProjectMember member;
    member.userId = 42;
    member.username = "alice";
    member.role = ProjectRole::Editor;

    const QJsonObject obj = member.toJson();
    EXPECT_EQ(obj.value("userId").toInt(-1), 42);
    EXPECT_EQ(obj.value("username").toString(), QString("alice"));
    EXPECT_EQ(obj.value("role").toString(), QString("editor"));
}

TEST(ProjectMemberJsonTest, DeserializesFromJson) {
    const QJsonObject obj{{"userId", 7}, {"username", "bob"}, {"role", "viewer"}};

    const ProjectMember member = ProjectMember::fromJson(obj);
    EXPECT_EQ(member.userId, 7);
    EXPECT_EQ(member.username, QString("bob"));
    EXPECT_EQ(member.role, ProjectRole::Viewer);
}

TEST(ProjectMemberJsonTest, UsesSafeDefaultsForMissingFields) {
    const QJsonObject obj{{"username", "charlie"}};

    const ProjectMember member = ProjectMember::fromJson(obj);
    EXPECT_EQ(member.userId, -1);
    EXPECT_EQ(member.username, QString("charlie"));
    EXPECT_EQ(member.role, ProjectRole::Unknown);
}
