#include "project_member.hpp"

QString roleToString(ProjectRole role)
{
    switch (role) {
    case ProjectRole::Owner:
        return "owner";
        break;
    case ProjectRole::Editor:
        return "editor";
        break;
    case ProjectRole::Viewer:
        return "viewer";
        break;

    default:
    return "unknown";
    break;
    }
}

ProjectRole roleFromString(const QString& roleStr)
{
    const QString s = roleStr.trimmed().toLower();

    if (s == "owner")  return ProjectRole::Owner;
    if (s == "editor") return ProjectRole::Editor;
    if (s == "viewer") return ProjectRole::Viewer;

    return ProjectRole::Unknown;
}

ProjectMember ProjectMember::fromJson(const QJsonObject& obj)
{
    ProjectMember member;
    member.userId   = obj.value("userId").toInt(-1);
    member.username = obj.value("username").toString();
    member.role     = roleFromString(obj.value("role").toString());
    member.online   = obj.value("online").toBool(false);
    return member;
}

QJsonObject ProjectMember::toJson() const
{
    QJsonObject obj;
    obj["userId"]   = userId;
    obj["username"] = username;
    obj["role"]     = roleToString(role);
    obj["online"]   = online;
    return obj;
}