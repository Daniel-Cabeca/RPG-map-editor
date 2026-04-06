#include "permission_management.hpp"

// ============================================================================
// Rôle de cette classe utilitaire
// ============================================================================
//
// Cette classe centralise les règles d'autorisation applicables aux rôles
// Owner / Editor / Viewer pour les différentes actions disponibles dans le
// projet (page de gestion du projet et page éditeur).
//
// Chaque fonction prend le rôle courant de l'utilisateur et retourne true si
// l'action est autorisée, false sinon.
//
// Remarque : plusieurs règles métier plus avancées sont encore à implémenter
// ailleurs dans le projet, par exemple :
// - garantir qu'il n'existe qu'un seul owner par projet,
// - gérer explicitement le transfert de propriété,
// - empêcher la suppression du owner sans transfert préalable.

// ============================================================================
// Permissions de la page projet
// ============================================================================

bool Permissions::canRename(ProjectRole role) {
    switch (role) {
        // Le propriétaire et l'éditeur peuvent renommer le projet
        case ProjectRole::Owner:
        case ProjectRole::Editor:
            return true;

        // Le viewer n'a qu'un accès en lecture
        case ProjectRole::Viewer:
            return false;
    }

    // Sécurité supplémentaire si une nouvelle valeur de rôle apparaît
    return false;
}

bool Permissions::canDelete(ProjectRole role) {
    switch (role) {
        // Seul le propriétaire peut supprimer le projet
        case ProjectRole::Owner:
            return true;

        case ProjectRole::Editor:
        case ProjectRole::Viewer:
            return false;
    }

    return false;
}

bool Permissions::canShare(ProjectRole role) {
    switch (role) {
        // Tous les rôles peuvent initier un partage dans l'état actuel des règles
        case ProjectRole::Owner:
        case ProjectRole::Editor:
        case ProjectRole::Viewer:
            return true;
    }

    return false;
}

bool Permissions::canExport(ProjectRole role) {
    switch (role) {
        // Tous les rôles peuvent exporter le projet
        case ProjectRole::Owner:
        case ProjectRole::Editor:
        case ProjectRole::Viewer:
            return true;
    }

    return false;
}

bool Permissions::canDuplicate(ProjectRole role) {
    switch (role) {
        // Tous les rôles peuvent dupliquer le projet
        case ProjectRole::Owner:
        case ProjectRole::Editor:
        case ProjectRole::Viewer:
            return true;
    }

    return false;
}

bool Permissions::canManagePermissions(ProjectRole role) {
    switch (role) {
        // Seul le propriétaire peut modifier les permissions des membres
        case ProjectRole::Owner:
            return true;

        case ProjectRole::Editor:
        case ProjectRole::Viewer:
            return false;
    }

    return false;
}

bool Permissions::canLeaveProject(ProjectRole role) {
    switch (role) {
        // Seul le propriétaire peut modifier les permissions des membres
        case ProjectRole::Owner:
        case ProjectRole::Editor:
        case ProjectRole::Viewer:
            return true;
    }

    return false;
}

bool Permissions::canDuplicateProject(ProjectRole role) {
    switch (role) {
        // Seul le propriétaire peut modifier les permissions des membres
        case ProjectRole::Owner:
        case ProjectRole::Editor:
        case ProjectRole::Viewer:
            return true;
    }

    return false;
}

// ============================================================================
// Permissions de la page éditeur
// ============================================================================

bool Permissions::canEditProject(ProjectRole role) {
    switch (role) {
        // Le propriétaire et l'éditeur peuvent modifier le contenu du projet
        case ProjectRole::Owner:
        case ProjectRole::Editor:
            return true;

        // Le viewer peut consulter, mais pas modifier
        case ProjectRole::Viewer:
            return false;
    }

    return false;
}
