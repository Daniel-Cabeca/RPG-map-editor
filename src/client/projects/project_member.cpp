#include "project_member.hpp"

// ============================================================================
// Conversion rôle <-> chaîne de caractères
// ============================================================================
// Ces fonctions utilitaires permettent de convertir les rôles du projet entre
// leur représentation C++ (enum) et leur représentation texte utilisée dans
// le JSON échangé ou sauvegardé.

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
        // Valeur de secours si le rôle ne correspond à aucun cas connu
        return "unknown";
        break;
    }
}

ProjectRole roleFromString(const QString& roleStr)
{
    // Normalise la chaîne reçue pour éviter les problèmes de casse
    // ou d'espaces parasites
    const QString s = roleStr.trimmed().toLower();

    if (s == "owner")  return ProjectRole::Owner;
    if (s == "editor") return ProjectRole::Editor;
    if (s == "viewer") return ProjectRole::Viewer;

    // Retourne Unknown si le texte reçu ne correspond à aucun rôle valide
    return ProjectRole::Unknown;
}

// ============================================================================
// Sérialisation / désérialisation d'un membre de projet
// ============================================================================

ProjectMember ProjectMember::fromJson(const QJsonObject& obj)
{
    ProjectMember member;

    // Reconstruit un objet ProjectMember à partir d'un objet JSON
    member.userId   = obj.value("userId").toInt(-1);
    member.username = obj.value("username").toString();
    member.role     = roleFromString(obj.value("role").toString());

    return member;
}

QJsonObject ProjectMember::toJson() const
{
    QJsonObject obj;

    // Convertit l'objet ProjectMember vers un format JSON facilement
    // transportable ou stockable
    obj["userId"]   = userId;
    obj["username"] = username;
    obj["role"]     = roleToString(role);

    return obj;
}
