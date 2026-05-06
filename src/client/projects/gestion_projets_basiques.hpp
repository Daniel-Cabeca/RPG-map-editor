////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/* Ce fichier contient la declaration de la classe ProjectRepository qui permet de communiquer avec le serveur et aussi la structure de donnees ProjectMetaData
    qui contient les metadonnees d'un projet.
*/

#pragma once                                //evite le double include
#include <string>
#include <unordered_map>
#include <vector>

#include <QString>
#include <QObject>
#include <QJsonObject>
#include <QJsonArray>
#include <QWebSocket>
#include <QAbstractSocket>

#include "project_member.hpp"


using ProjectId = int;          //pour lisibilite et clarte 
using UserId = int;


struct ProjectMetaData {                                                                //structure pour stocker les metadonnees d'un projet
    ProjectId id;
    std::string name;
    ProjectRole role;
    int mapWidthPx = 1500;
    int mapHeightPx = 1500;
    int scaleMeters = 1;
    int scalePixels = 1;
    double metersPerPixel = 1.0;
};

class ProjectRepository : public QObject  {
    Q_OBJECT

    signals:
        void networkError(const QString& message);
        void projectCreated(ProjectId id);
        void projectListReceived(const std::vector<ProjectMetaData>& list);
        void projectDeleted(bool success);
        void projectListChanged(ProjectId projectId, const QString& action);
        void projectOpened(ProjectId id,
                           ProjectRole role,
                           int mapWidthPx,
                           int mapHeightPx,
                           int scaleMeters,
                           int scalePixels,
                           const QJsonArray& history);
        void projectExportSnapshotReceived(ProjectId id,
                                           const QString& name,
                                           ProjectRole role,
                                           int mapWidthPx,
                                           int mapHeightPx,
                                           int scaleMeters,
                                           int scalePixels,
                                           const QJsonArray& history);
        void projectRenamed(bool success);
        void membersListReceived(const std::vector<ProjectMember>& members);
        void memberRoleUpdated(bool success);
        void memberRemoved(bool success);
        void shareCodeGenerated(const QString& code);
        void projectDuplicated(bool success);
        void onLiveRoleChanged_signal(ProjectId p_id, UserId userId, ProjectRole role);

    private:
        UserId userId;
        std::string data_repository_path;                                                  // on s'attende a avoir un repertoire connu par le serveur
        std::unordered_map<ProjectId, ProjectMetaData> projects;                          //unordered_map car l'ordre n'importe pas (metadonnees)
        std::unordered_map<UserId, ProjectMember> members;                                  // liste des members <userId, ProjectMember(=username,role)>
        QWebSocket* m_webSocket = nullptr;
        
    public:
        ProjectRepository(QWebSocket* ws,int userId, QObject* parent) 
            : QObject(parent), userId(userId), m_webSocket(ws){}

        //*** Gestion des requetes ***/

        /* Envoie une requete au serveur */
        void sendRequest(const QString& name, const QJsonObject& payload);

        /* Envoie requete de creation d'un projet au serveur */
        void sendRequest_create(std::string name, int mapWidthPx, int mapHeightPx, int scaleMeters, int scalePixels);

        /* Envoie requete de d'ouverture d'un projet au serveur */
        void sendRequest_join(const ProjectId projectId);

        /* Envoie requete de suppression d'un projet au serveur */
        void sendRequest_delete(const ProjectId projectId);

        /* Demande un snapshot lecture seule pour exporter un projet sans rejoindre sa room. */
        void sendRequest_exportSnapshot(const ProjectId projectId);

        /* Envoie requete de liste des projets au serveur 
        
            ///action -> serveur confirme -> client redemande la vérité au serveur///
            
        cette fonction permet de s'assurer que le serveur donne la vraie liste
        */
        void sendRequest_projectlist();

        /* Envoie la requete de modification de nom d'un projet */
        void sendRequest_rename(const ProjectId projectId, const std::string& new_name);

        /* Envoie la requete de duplication d'un projet */
        void sendRequest_duplicate(const ProjectId projectId);

        /* Traitement des messages recus */
        void onTextMessageReceived(QString message);


        void sendRequest_projectMemberslist(ProjectId projectId);
        void sendRequest_updateMemberRole(ProjectId projectId, UserId targetUserId, ProjectRole newRole);

        // Envoie la requete de suppression d'un membre
        void sendRequest_removeMember(ProjectId projectIdm , UserId targetUserId);
        void sendRequest_leaveProject(ProjectId projectId, UserId targetUserId);

        void sendRequest_shareCode(UserId userId, ProjectId projectId, ProjectRole role);
        void sendRequest_joinMembers(UserId userId, QString code);
};
