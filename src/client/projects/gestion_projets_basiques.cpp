#include <iostream>
#include "gestion_projets_basiques.hpp"

#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QtGlobal>
#include <QJsonParseError>

////////////////////////////////////////////////////////////////////////////////////////////
//*** Gestion des requetes ***//////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////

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
void ProjectRepository::sendRequest_create(std::string name, int mapWidthPx, int mapHeightPx, int scaleMeters, int scalePixels) {
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {                       //gestion d'erreur si serveur non connecte
    emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
    return;
    }

    if (mapWidthPx <= 0 || mapHeightPx <= 0 || scaleMeters <= 0 || scalePixels <= 0) {
        emit networkError("Impossible de créer le projet : dimensions ou échelle invalides.");
        return;
    }

    QJsonObject payload;                                                               //donnees de la requete
    payload["name"] = QString::fromStdString(name);
    payload["userId"] = userId;
    payload["mapWidthPx"] = mapWidthPx;
    payload["mapHeightPx"] = mapHeightPx;
    payload["scaleMeters"] = scaleMeters;
    payload["scalePixels"] = scalePixels;
    payload["metersPerPixel"] = static_cast<double>(scaleMeters) / static_cast<double>(scalePixels);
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



/////////////////////////////
/* requetes de Permissions */
/////////////////////////////

/* Envoie requete de liste des membres d'un projet au serveur */
void ProjectRepository::sendRequest_projectMemberslist(ProjectId projectId){
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {                       //gestion d'erreur si serveur non connecte
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }

    QJsonObject payload;
    payload["projectId"] = projectId;
    sendRequest("req.project.members.list",payload);
}

/* Envoie requete de changement de rôle d'un membre d'un projet au serveur */
void ProjectRepository::sendRequest_updateMemberRole(ProjectId projectId, UserId targetUserId, ProjectRole newRole){
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {                       //gestion d'erreur si serveur non connecte
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }

    QJsonObject payload;
    payload["projectId"] = projectId;
    payload["targetUserId"] = targetUserId;
    payload["newRole"] = roleToString(newRole);
    sendRequest("req.project.members.updateRole",payload);
}

/* Envoie requete de suppression d'un membre d'un projet au serveur */
void ProjectRepository::sendRequest_removeMember(ProjectId projectId, UserId targetUserId){
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {                       //gestion d'erreur si serveur non connecte
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }

    QJsonObject payload;
    payload["projectId"] = projectId;
    payload["targetUserId"] = targetUserId;
    sendRequest("req.project.members.remove",payload);
}


void ProjectRepository::sendRequest_shareCode(UserId userId, ProjectId projectId, ProjectRole role){
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {                       //gestion d'erreur si serveur non connecte
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }
    QJsonObject payload;
    payload["userId"] = userId;
    payload["projectId"] = projectId;
    payload["role"] = roleToString(role);
    sendRequest("req.project.share",payload);
}

void ProjectRepository::sendRequest_joinMembers(UserId userId, QString code){
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {                       //gestion d'erreur si serveur non connecte
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }
    QJsonObject payload;
    payload["userId"] = userId;
    payload["code"] = code;
    sendRequest("req.member.join",payload);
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
        
        //ProjectRole role = roleFromString(payload.value("role").toString());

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
            meta.role = roleFromString(obj.value("role").toString("viewer"));
            meta.mapWidthPx = obj.value("mapWidthPx").toInt(1500);
            meta.mapHeightPx = obj.value("mapHeightPx").toInt(1500);
            meta.scaleMeters = obj.value("scaleMeters").toInt(1);
            meta.scalePixels = obj.value("scalePixels").toInt(1);
            meta.metersPerPixel = obj.value("metersPerPixel").toDouble(
                static_cast<double>(meta.scaleMeters) / static_cast<double>(qMax(1, meta.scalePixels))
            );


            projects.emplace(meta.id, meta);

            res.push_back(meta);
        }
        
        emit projectListReceived(res);;                                                           // signal 
        return;
    }


    // DELETE OK
    if (type == "res.project.deleted") {
        bool success = payload.value("success_state").toBool(false);
        qDebug() << "Parsed delete success =" << success;
        emit projectDeleted(success);                                                           // signal 
        return;
    }


    // JOIN OK
    if (type == "res.project.joined") {
        ProjectId id = payload.value("projectId").toInt();                                      // serv envoie id
        const int mapWidthPx = payload.value("mapWidthPx").toInt(1500);
        const int mapHeightPx = payload.value("mapHeightPx").toInt(1500);
        const int scaleMeters = payload.value("scaleMeters").toInt(1);
        const int scalePixels = payload.value("scalePixels").toInt(1);
        emit projectOpened(id, mapWidthPx, mapHeightPx, scaleMeters, scalePixels);               // signal 
        return;
    }


    // RENAME OK
    if (type == "res.project.renamed"){
        bool success = payload.value("success_state").toBool(false);
        emit projectRenamed(success);
    }

    // SHARE OK
    if (type == "res.project.shared"){
        QString code = payload.value("code").toString();
        emit shareCodeGenerated(code);
        return;
    }

    // JOINED MEMBER OK
    if (type == "member.joined"){
        sendRequest_projectlist();
        return;
    }

/* /////////// Permissions /////////// */

    // MEMBERS LIST OK
    if(type == "res.project.members.list_ok"){
        if (!payload.contains("membersList") || !payload.value("membersList").isArray()) {
            emit networkError("Réponse members_list_ok invalide : members list absent");
            return;
        }

        const QJsonArray arr = payload.value("membersList").toArray();              //on recupere le tableau arr 

        
        members.clear();                                                           // on reconstruit projects depuis la réponse

        std::vector<ProjectMember> res;
        res.reserve(arr.size());

        for (const auto& data : arr) {
            if (!data.isObject()) continue;
            QJsonObject obj = data.toObject();

            ProjectMember member;
            member.userId = obj.value("userId").toInt();
            member.username = obj.value("username").toString();
            member.role = roleFromString(obj.value("role").toString());

            members.emplace(member.userId, member);
            res.push_back(member);
        }
        
        emit membersListReceived(res);                                                           // signal 
        return;
    }

    if(type == "res.project.members.updateRole_ok"){
        bool success = payload.value("success_state").toBool(false);
        qDebug() << "Parsed update role member success =" << success;
        emit memberRoleUpdated(success);
        return;
    }

    if(type =="res.project.members.remove_ok"){
        bool success = payload.value("success_state").toBool(false);
        qDebug() << "Parsed remove role member success =" << success;
        emit memberRemoved(success);
        return;
    }
}

