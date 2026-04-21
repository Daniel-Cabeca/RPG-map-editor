/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/* Permet d'accorder des permissions aux membres du projet, les permissions sont initialiser ici en fonction du role
*/

#pragma once
#include "project_member.hpp"

class Permissions {
public:
    static bool canRename(ProjectRole role);                                             //static pour pas créer des objets inutilement 
    static bool canDelete(ProjectRole role);
    static bool canShare(ProjectRole role);
    static bool canExport(ProjectRole role);
    static bool canDuplicate(ProjectRole role);
    static bool canManagePermissions(ProjectRole role);
    static bool canEditProject(ProjectRole role);
    static bool canLeaveProject(ProjectRole role);
    static bool canDuplicateProject(ProjectRole role);
};