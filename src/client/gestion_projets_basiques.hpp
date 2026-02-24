#pragma once                                //evite le double include
#include <string>
#include <unordered_map>
#include <vector>

#include <QString>
#include <QObject>
#include <QJsonObject>
#include <QWebSocket>
#include <QAbstractSocket>  

using ProjectId = int;          //pour lisibilite et clarte 


struct ProjectMetaData {                                                                //structure pour stocker les metadonnees d'un projet
    ProjectId id;
    std::string name;
    int width = 0;
    int height = 0;
};

class ProjectRepository : public QObject  {
    Q_OBJECT

    signals:
        void networkError(const QString& message);
        void projectCreated(int projectId);
        void projectListReceived(const std::vector<ProjectMetaData>& list);
        void projectDeleted(bool success);
        void projectOpened(ProjectId id);

    private:
        std::string data_repository_path;                                                  // on s'attende a avoir un repertoire connu par le serveur
        std::unordered_map<ProjectId, ProjectMetaData> projects;                          //unordered_map car l'ordre n'importe pas (metadonnees)
        QWebSocket* m_webSocket = nullptr;

    public:
        ProjectRepository(QWebSocket* ws, QObject* parent) : QObject(parent), m_webSocket(ws){}

        // ProjectRepository(std::string path) : data_repository_path(std::move(path)) {} //move pour eviter la copie, constructeur pour path flexible

        // /* Cree un nouveau projet*/
        // ProjectMetaData create_project(std::string name, int width, int height);

        // /* Renvoie la liste des projets */
        // std::vector<ProjectMetaData> list_projects() const;

        // /* Regarde si un projet existe */
        // bool exists(const ProjectId& id) const;

        // /* Supprime un projet */
        // bool remove_project(const ProjectId& id);

        // /* Ouvre un projet */
        // ProjectMetaData open_project(const ProjectId& id) const;



        //*** Gestion des requetes ***/

        /* Envoie une requete au serveur */
        void sendRequest(const QString& name, const QJsonObject& payload);

        /* Envoie requete de creation d'un projet au serveur */
        void sendRequest_create(std::string name);

        /* Envoie requete de d'ouverture d'un projet au serveur */
        void sendRequest_join(const ProjectId projectId);

        /* Envoie requete de suppression d'un projet au serveur */
        void sendRequest_delete(const ProjectId projectId);

        /* Envoie requete de liste des projets au serveur */
        void sendRequest_projectlist();

        /* Traitement des messages recus */
        void onTextMessageReceived(QString message);
};
