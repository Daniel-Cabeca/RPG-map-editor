#include <iostream>
#include "gestion_projets_basiques.hpp"

#include <boost/uuid/uuid.hpp>
#include <boost/uuid/uuid_generators.hpp>
#include <boost/uuid/uuid_io.hpp>

#include <nlohmann/json.hpp>
#include <fstream>
#include <boost/filesystem.hpp>

#include <stdexcept>
#include <QJsonObject>
#include <QJsonDocument>
//std::invalid_argument    paramètres invalides
//std::runtime_error       erreur I/O, fichier, JSON
//std::logic_error         incohérence interne
// methode what()          description de l'erreur


namespace fs = boost::filesystem;

// //Generateur de UUID
// static ProjectId generate_uuid() {

//     const auto new_id = boost::uuids::random_generator()();
//     return boost::uuids::to_string(new_id);
// };

/* Cree un nouveau projet*/
ProjectMetaData ProjectRepository::create_project(std::string name, int width, int height){


	if (width <= 0 || height <= 0) {                                                             //gestion erreur : largeur et hauteur doivent etre positives
        throw std::runtime_error("Width and height must be positive");                              
    }

    ProjectMetaData new_meta;
    //new_meta.id = generate_uuid();
    new_meta.name = name;
    new_meta.width = width;
    new_meta.height = height;
                                    
    sendRequest_create();                                                   //envoie requete de creation au serveur

    
    projects.emplace(new_meta.id, new_meta);                                //projects = new_meta;
    

    return new_meta;


};

/* Renvoie la liste des projets */
std::vector<ProjectMetaData> ProjectRepository::list_projects() const{
    std::vector<ProjectMetaData> res;
    sendRequest_projectlist();                                              //envoie requete de liste des projets au serveur

    // for(const std::pair<const ProjectId,ProjectMetaData> &p : projects){
    //     res.push_back(p.second);
    // }
    return res;
};

/* Regarde si un projet existe */
bool ProjectRepository::exists(const ProjectId& id) const{
    return projects.find(id) != projects.end();                                 //parcours unordered_map et trouve id
};

/* Supprime un projet */
bool ProjectRepository::remove_project(const ProjectId& id) {
    auto it = projects.find(id);                                            //utilisation iterateur car modifier dans une boucle -> comportement en cpp decourage       
    if (it == projects.end()) {                                             // it = id si trouvee
        return false;
    }

    sendRequest("req.project.delete");                                                  //envoie requete de suppression au serveur

    projects.erase(it);                                                                 //supprime les metadonnees

    return true;
};

/* Ouvre un projet */
ProjectMetaData ProjectRepository::open_project(const ProjectId& id) const {
    
    if (!exists(id)) {
        throw std::invalid_argument("Project does not exist: " + id);
    }

    sendRequest_join();                                                             //envoie requete de join au serveur
    
    return projects.at(id);

};


//*** Gestion des requetes ***/

/* Envoie une requete au serveur */
void ProjectRepository::sendRequest(const QString& type) {
    QJsonObject payload;
    payload["name"] = name;
    payload["id"] = id;
    //...(donnees du projet)

    QJsonObject root;
    root["type"] = type;
    root["payload"] = payload;
    root["requestId"] = 1;

    QJsonDocument doc(root);
    m_webSocket.sendTextMessage(doc.toJson(QJsonDocument::Compact));
}

/* Envoie requete de creation d'un projet au serveur */
void ProjectRepository::sendRequest_create() {
    if (m_webSocket.state() != QAbstractSocket::ConnectedState) {                       //gestion d'erreur si serveur non connecte
    emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
    return;
}

    sendRequest("req.project.create");                                      
}

/* Envoie requete de d'ouverture d'un projet au serveur */
void ProjectRepository::sendRequest_join() {
    if (m_webSocket.state() != QAbstractSocket::ConnectedState) {
    emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
    return;
}

    sendRequest("req.project.join");                                      
}

/* Envoie requete de suppression d'un projet au serveur */
void ProjectRepository::sendRequest_delete() {
    if (m_webSocket.state() != QAbstractSocket::ConnectedState) {
    emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
    return;
}

    sendRequest("req.project.delete");                                      
}

/* Envoie requete de liste des projets au serveur */
void ProjectRepository::sendRequest_projectlist() {
    if (m_webSocket.state() != QAbstractSocket::ConnectedState) {
    emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
    return;
}

    sendRequest("req.project.list");                                      
}

