/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/* structure de donnees metier qui represente un membre d’un projet.
*/


#pragma once

#include <QString>
#include <QJsonObject>

enum class ProjectRole {
    Owner,
    Editor,
    Viewer,
    Unknown //par defaut pour initialiser la structure
};

struct ProjectMember {
    int userId = -1;
    QString username;
    ProjectRole role = ProjectRole::Unknown;

    static ProjectMember fromJson(const QJsonObject& obj);
    QJsonObject toJson() const;
};

QString roleToString(ProjectRole role);
ProjectRole roleFromString(const QString& roleStr);

