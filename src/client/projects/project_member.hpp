#pragma once

#include <QString>
#include <QJsonObject>

enum class ProjectRole {
    Owner,
    Editor,
    Viewer,
    Unknown                                 //si pas acces au projet
};

struct ProjectMember {
    int userId = -1;
    QString username;
    ProjectRole role = ProjectRole::Unknown;
    // bool online = false;

    static ProjectMember fromJson(const QJsonObject& obj);
    QJsonObject toJson() const;
};

QString roleToString(ProjectRole role);
ProjectRole roleFromString(const QString& roleStr);

