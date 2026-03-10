#include <iostream>
#include "gestion_projets_basiques.hpp"

#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonParseError>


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
    root["requestId"] = 1;                                                              // requestId n'est pas tres utile actuellement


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

// Envoie la requete de modification de nom d'un projet
void ProjectRepository::sendRequest_rename(const ProjectId projectId, const std::string& new_name){
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
    return;
    }
    QJsonObject payload;
    payload["name"] = QString::fromStdString(new_name);
    payload["projectId"] = projectId;
    sendRequest("req.project.rename",payload);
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


    // ERREUR GENERIQUE PROJET
    if (type == "err.project") {                                                                                            
        const QString msg = payload.value("message").toString(root.value("message").toString("Erreur projet")); 
        emit networkError(msg);
        return;
    }


    // CREATE OK
    if (type == "res.project.create_ok") {

        int projectId = payload.value("projectId").toInt(-1);
        if (projectId < 0) { emit networkError("create_ok sans projectId"); return; }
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
        const int state = payload.value("success_state").toInt(0);
        bool success = payload.value("success_state").toBool(false);
        qDebug() << "Parsed delete success =" << success;
        emit projectDeleted(success);                                                           // signal 
        return;
    }


    // JOIN OK
    if (type == "res.project.join_ok") {
        
        ProjectId id = payload.value("projectId").toInt();                                      // serv envoie id
        emit projectOpened(id);                                                                  // signal 
        return;
    }


    // RENAME OK
    if (type == "res.project.renamed"){
        bool success = payload.value("success_state").toBool(false);
        emit projectRenamed(success);
    }

}

