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
#include <QJsonArray>
#include <QJsonParseError>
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

// /* Cree un nouveau projet*/
// ProjectMetaData ProjectRepository::create_project(std::string name){


// // 	if (width <= 0 || height <= 0) {                                                             //gestion erreur : largeur et hauteur doivent etre positives
// //         throw std::runtime_error("Width and height must be positive");                              
// //     }

//     ProjectMetaData new_meta;
//     new_meta.id = ;
// //     new_meta.name = name;
// //     new_meta.width = width;
// //     new_meta.height = height;
                                    
// //     sendRequest_create(name);                                                   //envoie requete de creation au serveur

    
// //     projects.emplace(new_meta.id, new_meta);                                //projects = new_meta;
    

//     return new_meta;


// };

// /* Renvoie la liste des projets 
// std::vector<ProjectMetaData> ProjectRepository::list_projects() const{
//     std::vector<ProjectMetaData> res;
//     sendRequest_projectlist();                                              //envoie requete de liste des projets au serveur

//     // for(const std::pair<const ProjectId,ProjectMetaData> &p : projects){
//     //     res.push_back(p.second);
//     // }
//     return res;
// };

// */

// /* Regarde si un projet existe */               //potentiellement inutile
// bool ProjectRepository::exists(const ProjectId& id) const{
//     return projects.find(id) != projects.end();                                 //parcours unordered_map et trouve id
// };

// /* Supprime un projet */
// bool ProjectRepository::remove_project(const ProjectId& id) {
//     auto it = projects.find(id);                                            //utilisation iterateur car modifier dans une boucle -> comportement en cpp decourage       
//     if (it == projects.end()) {                                             // it = id si trouvee
//         return false;
//     }

//     sendRequest("req.project.delete");                                                  //envoie requete de suppression au serveur

//     projects.erase(it);                                                                 //supprime les metadonnees

//     return true;
// };

// /* Ouvre un projet */
// ProjectMetaData ProjectRepository::open_project(const ProjectId& id) const {
    
//     if (!exists(id)) {
//         throw std::invalid_argument("Project does not exist: " + id);
//     }

//     sendRequest_join();                                                             //envoie requete de join au serveur

//     return projects.at(id);

// };


//*** Gestion des requetes ***/

/* Envoie une requete au serveur */
void ProjectRepository::sendRequest(const QString& type, const QJsonObject& payload) {
    if (!m_webSocket) {
    emit networkError("WebSocket null");
    return;
}
    QJsonObject root;
    root["type"] = type;
    root["payload"] = payload;
    root["requestId"] = 1;


    QJsonDocument doc(root);
    m_webSocket->sendTextMessage(doc.toJson(QJsonDocument::Compact));
}

/* Envoie requete de creation d'un projet au serveur */
void ProjectRepository::sendRequest_create(std::string name) {
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {                       //gestion d'erreur si serveur non connecte
    emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
    return;
    }

    
    QJsonObject payload;                                                               //donnees de la requete
    payload["name"] = QString::fromStdString(name);

    sendRequest("req.project.create",payload);                                      
}

/* Envoie requete de d'ouverture d'un projet au serveur */
void ProjectRepository::sendRequest_join(const ProjectId projectId) {
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {
    emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
    return;
    }

    QJsonObject payload;
    payload["projectId"] = projectId;
    sendRequest("req.project.join", payload);                                      
}

/* Envoie requete de suppression d'un projet au serveur */
void ProjectRepository::sendRequest_delete(const ProjectId projectId) {
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {
    emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
    return;
    }

    QJsonObject payload;
    payload["projectId"] = projectId;
    sendRequest("req.project.delete", payload);                                      
}

/* Envoie requete de liste des projets au serveur */
void ProjectRepository::sendRequest_projectlist() {
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {
    emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
    return;
    }

    sendRequest("req.project.list",QJsonObject{});                                  //payload vide                                  
}


/* Recois la reponse du serveur */
void ProjectRepository::onTextMessageReceived(QString message) {

    QJsonParseError parseErr;
    QJsonDocument doc = QJsonDocument::fromJson(message.toUtf8(), &parseErr);                    //convertir en json    

    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        emit networkError("Message reçu invalide (JSON) : " + parseErr.errorString());
        return;
    }

    QJsonObject root = doc.object();
    QString type = root["type"].toString();
    QJsonObject payload = root["payload"].toObject();

    // Recevied message (for debugging)
    std::cout << "Message du serveur : " << message.toStdString() << std::endl;


    // ERREUR GENERIQUE PROJET
    if (type == "err.project") {                                                                                            
        const QString msg = payload.value("message").toString(root.value("message").toString("Erreur projet")); 
        emit networkError(msg);
        return;
    }

    // CREATE OK
    if (type == "res.project.create_ok") {
        std::cout << "Projet " << " créé ! signal recu res.project.create_ok" << std::endl;                    //debug


        const int projectId = payload.contains("projectId");

        std::cout << "Projet " << projectId << " créé ! (debug)" << std::endl;              //debug
        payload.value("projectId").toInt();                                       


        emit projectCreated(projectId);                                                 // signal 

        return;
    }

    // LIST OK
    if (type == "res.project.list_ok") {
        if (!payload.contains("projectList") || !payload.value("projectList").isArray()) {
            emit networkError("Réponse list_ok invalide : projectList absent");
            return;
        }

        const QJsonArray arr = payload.value("projectList").toArray();              //on recupere le tableau arr 

        
        projects.clear();                                                           // on reconstruit projects depuis la réponse

        std::vector<ProjectMetaData> res;
        res.reserve(arr.size());

        for (const auto& data : arr) {
            if (!data.isObject()) continue;
            QJsonObject obj = data.toObject();

            ProjectMetaData meta;
            meta.id = obj.value("id").toInt();
            meta.name = obj.value("name").toString().toStdString();
            meta.width = obj.value("width").toInt();
            meta.height = obj.value("height").toInt();

            
            projects.emplace(meta.id, meta);

            res.push_back(meta);
        }
        
        emit projectListReceived(res);;                                                           // signal 
        return;
    }
    // DELETE OK
    if (type == "res.project.deleted") {
        const bool success = payload.value("success_state").toBool(false);

        emit projectDeleted(success);                                                           // signal 
        return;
    }


    // JOIN OK
    if (type == "res.project.join_ok") {
        
        ProjectId id = payload.value("projectId").toInt();                                      // serv  envoye id
        emit projectOpened(id);                                                                  // signal 
        return;
    }


}

