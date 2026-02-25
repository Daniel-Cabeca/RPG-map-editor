#pragma once                                //evite le double include
#include <string>
#include <unordered_map>
#include <vector>
#include <QString>

using ProjectId = std::string;          //pour lisibilite et clarte 


struct ProjectMetaData {                                                                //structure pour stocker les metadonnees d'un projet
    ProjectId id;
    std::string name;
    int width = 0;
    int height = 0;
};

class ProjectRepository {

    std::string data_repository_path;                                                  // on s'attende a avoir un repertoire connu par le serveur
    std::unordered_map<ProjectId, ProjectMetaData> projects;                          //unordered_map car l'ordre n'importe pas (metadonnees)
    void load_from_disk();

    public:
        ProjectRepository(std::string path) : data_repository_path(std::move(path)) {load_from_disk();} //move pour eviter la copie, constructeur pour path flexible

        /* Cree un nouveau projet*/
        ProjectMetaData create_project(std::string name, int width, int height);

        /* Renvoie la liste des projets */
        std::vector<ProjectMetaData> list_projects() const;

        /* Regarde si un projet existe */
        bool exists(const ProjectId& id) const;

        /* Supprime un projet */
        bool remove_project(const ProjectId& id);

        /* Ouvre un projet */
        ProjectMetaData open_project(const ProjectId& id) const;

        void sendRequest(const QString& name);
};
