#include <iostream>
#include "gestion_projets_basiques.hpp"

#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QtGlobal>
#include <QJsonParseError>

namespace {

int jsonValueToInt(const QJsonValue& value, int defaultValue = -1)
{
    if (value.isDouble()) {
        return value.toInt(defaultValue);
    }

    if (value.isString()) {
        bool ok = false;
        const int parsed = value.toString().toInt(&ok);
        return ok ? parsed : defaultValue;
    }

    return defaultValue;
}

} // namespace

// ============================================================================
// Envoi générique des requêtes au serveur
// ============================================================================

void ProjectRepository::sendRequest(const QString& type, const QJsonObject& payload) {
    // Vérifie que le pointeur vers le WebSocket a bien été initialisé
    if (!m_webSocket) {
        emit networkError("WebSocket null");
        return;
    }

    // Construit l'enveloppe JSON commune à toutes les requêtes client -> serveur
    QJsonObject root;
    root["type"] = type;
    root["payload"] = payload;
    root["requestId"] = 1; // requestId n'est pas encore vraiment exploité côté client

    // Sérialise la requête puis l'envoie sous forme de texte via le WebSocket
    QJsonDocument doc(root);
    m_webSocket->sendTextMessage(doc.toJson(QJsonDocument::Compact));
}

// ============================================================================
// Requêtes de gestion des projets
// ============================================================================

void ProjectRepository::sendRequest_create(std::string name, int mapWidthPx, int mapHeightPx, int scaleMeters, int scalePixels) {
    // Refuse l'envoi si le client n'est pas connecté au serveur
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }

    // Validation minimale des dimensions et de l'échelle avant envoi
    if (mapWidthPx <= 0 || mapHeightPx <= 0 || scaleMeters <= 0 || scalePixels <= 0) {
        emit networkError("Impossible de créer le projet : dimensions ou échelle invalides.");
        return;
    }

    // Construit les données décrivant le nouveau projet
    QJsonObject payload;
    payload["name"] = QString::fromStdString(name);
    payload["mapWidthPx"] = mapWidthPx;
    payload["mapHeightPx"] = mapHeightPx;
    payload["scaleMeters"] = scaleMeters;
    payload["scalePixels"] = scalePixels;

    // Cette valeur redondante permet d'avoir directement l'échelle sous forme de ratio
    payload["metersPerPixel"] = static_cast<double>(scaleMeters) / static_cast<double>(scalePixels);

    sendRequest("req.project.create", payload);
}

void ProjectRepository::sendRequest_join(const ProjectId projectId) {
    // Refuse l'envoi si le client n'est pas connecté au serveur
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }

    // Demande l'ouverture d'un projet existant
    QJsonObject payload;
    payload["projectId"] = projectId;
    sendRequest("req.project.join", payload);
}

void ProjectRepository::sendRequest_delete(const ProjectId projectId) {
    // Refuse l'envoi si le client n'est pas connecté au serveur
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }

    // Demande la suppression d'un projet existant
    QJsonObject payload;
    payload["projectId"] = projectId;
    sendRequest("req.project.delete", payload);
}

void ProjectRepository::sendRequest_exportSnapshot(const ProjectId projectId) {
    // Refuse l'envoi si le client n'est pas connecté au serveur
    if (!m_webSocket || m_webSocket->state() != QAbstractSocket::ConnectedState) {
        emit networkError("Impossible d'exporter : serveur déconnecté.");
        return;
    }

    // Demande les données persistées du projet sans rejoindre la room réseau.
    QJsonObject payload;
    payload["projectId"] = projectId;
    sendRequest("req.project.export_snapshot", payload);
}

void ProjectRepository::sendRequest_projectlist() {
    // Refuse l'envoi si le client n'est pas connecté au serveur
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }

    // La liste des projets ne nécessite pas d'information supplémentaire
    sendRequest("req.project.list", QJsonObject{});
}

void ProjectRepository::sendRequest_rename(const ProjectId projectId, const std::string& new_name){
    // Refuse l'envoi si le client n'est pas connecté au serveur
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }

    // Demande le renommage d'un projet
    QJsonObject payload;
    payload["name"] = QString::fromStdString(new_name);
    payload["projectId"] = projectId;
    sendRequest("req.project.rename", payload);
}

void ProjectRepository::sendRequest_duplicate(const ProjectId projectId){
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }

    QJsonObject payload;
    payload["projectId"] = projectId;
    sendRequest("req.project.duplicate", payload);
    
}
// ============================================================================
// Requêtes liées aux permissions et au partage
// ============================================================================

void ProjectRepository::sendRequest_projectMemberslist(ProjectId projectId){
    // Refuse l'envoi si le client n'est pas connecté au serveur
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }

    // Demande la liste des membres associés à un projet
    QJsonObject payload;
    payload["projectId"] = projectId;
    sendRequest("req.project.members.list", payload);
}

void ProjectRepository::sendRequest_updateMemberRole(ProjectId projectId, UserId targetUserId, ProjectRole newRole){
    // Refuse l'envoi si le client n'est pas connecté au serveur
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }

    // Demande la mise à jour du rôle d'un membre dans un projet donné
    QJsonObject payload;
    payload["projectId"] = projectId;
    payload["targetUserId"] = targetUserId;
    payload["newRole"] = roleToString(newRole);
    sendRequest("req.project.member.update_role", payload);
}

void ProjectRepository::sendRequest_removeMember(ProjectId projectId, UserId targetUserId){
    // Refuse l'envoi si le client n'est pas connecté au serveur
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }

    // Demande le retrait d'un membre du projet
    QJsonObject payload;
    payload["projectId"] = projectId;
    payload["targetUserId"] = targetUserId;
    sendRequest("req.project.member.remove", payload);
}

void ProjectRepository::sendRequest_leaveProject(ProjectId projectId, UserId targetUserId){
    // Refuse l'envoi si le client n'est pas connecté au serveur
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }

    // Demande le retrait d'un membre du projet
    QJsonObject payload;
    payload["projectId"] = projectId;
    payload["targetUserId"] = targetUserId;
    sendRequest("req.project.member.leave", payload);
}

void ProjectRepository::sendRequest_shareCode(UserId userId, ProjectId projectId, ProjectRole role){
    // Refuse l'envoi si le client n'est pas connecté au serveur
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }

    // Demande la génération d'un code de partage avec le rôle associé
    QJsonObject payload;
    payload["projectId"] = projectId;
    payload["role"] = roleToString(role);
    sendRequest("req.project.share", payload);
}

void ProjectRepository::sendRequest_joinMembers(UserId userId, QString code){
    // Refuse l'envoi si le client n'est pas connecté au serveur
    if (m_webSocket->state() != QAbstractSocket::ConnectedState) {
        emit networkError("Impossible d'envoyer la requête : serveur déconnecté.");
        return;
    }

    // Utilise un code de partage pour rejoindre un projet
    QJsonObject payload;
    payload["code"] = code;
    sendRequest("req.member.join", payload);
}

// ============================================================================
// Réception et traitement des réponses du serveur
// ============================================================================

void ProjectRepository::onTextMessageReceived(QString message) {
    // Tente de parser le texte reçu comme un document JSON
    QJsonParseError parseErr;
    QJsonDocument doc = QJsonDocument::fromJson(message.toUtf8(), &parseErr);

    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        emit networkError("Message reçu invalide (JSON) : " + parseErr.errorString());
        return;
    }

    QJsonObject root = doc.object();
    QString type = root["type"].toString();
    QJsonObject payload = root["payload"].toObject();

    // ------------------------------------------------------------------------
    // Erreur générique sur une opération de projet
    // ------------------------------------------------------------------------
    if (type == "err.project") {
        const QString msg = payload.value("message").toString(root.value("message").toString("Erreur projet"));
        emit networkError(msg);
        return;
    }

    if (type == "err.operation_failed") {
        const QString msg = payload.value("message").toString(root.value("message").toString("Opération impossible"));



        emit networkError(msg);             //newtork Error???? peut etre mettre un signal special



        return;
        
    }

    // ------------------------------------------------------------------------
    // Création de projet réussie
    // ------------------------------------------------------------------------
    if (type == "res.project.create_ok") {
        const int projectId = jsonValueToInt(payload.value("projectId"), -1);
        if (projectId < 0) {
            emit networkError("create_ok sans projectId");
            return;
        }

        // Le signal informe la couche UI qu'un nouveau projet a été créé
        emit projectCreated(projectId);
        return;
    }

    // ------------------------------------------------------------------------
    // Réception de la liste des projets
    // ------------------------------------------------------------------------
    if (type == "res.project.list_ok") {
        if (!payload.contains("projectList") || !payload.value("projectList").isArray()) {
            emit networkError("Réponse list_ok invalide : projectList absent");
            return;
        }

        const QJsonArray arr = payload.value("projectList").toArray();

        // On remplace entièrement l'état local par la réponse du serveur
        projects.clear();

        std::vector<ProjectMetaData> res;
        res.reserve(arr.size());

        for (const auto& data : arr) {
            if (!data.isObject()) {
                continue;
            }
            QJsonObject obj = data.toObject();

            ProjectMetaData meta;
            meta.id = jsonValueToInt(obj.value("id"), -1);
            if (meta.id < 0) {
                continue;
            }

            meta.name = obj.value("name").toString().toStdString();
            meta.role = roleFromString(obj.value("role").toString("viewer"));
            meta.mapWidthPx = obj.value("mapWidthPx").toInt(1500);
            meta.mapHeightPx = obj.value("mapHeightPx").toInt(1500);
            meta.scaleMeters = obj.value("scaleMeters").toInt(1);
            meta.scalePixels = obj.value("scalePixels").toInt(1);

            // Si le serveur n'envoie pas le ratio, on le reconstruit localement
            meta.metersPerPixel = obj.value("metersPerPixel").toDouble(
                static_cast<double>(meta.scaleMeters) / static_cast<double>(qMax(1, meta.scalePixels))
            );

            // Stockage dans la table d'accès rapide et dans le vecteur envoyé à l'UI
            projects.emplace(meta.id, meta);
            res.push_back(meta);
        }

        emit projectListReceived(res);
        return;
    }

    // ------------------------------------------------------------------------
    // Suppression de projet confirmée
    // ------------------------------------------------------------------------
    if (type == "res.project.deleted") {
        bool success = payload.value("success_state").toBool(false);
        qDebug() << "Parsed delete success =" << success;
        emit projectDeleted(success);
        return;
    }

    // ------------------------------------------------------------------------
    // Ouverture de projet confirmée
    // ------------------------------------------------------------------------
    if (type == "res.project.joined") {
        // Le serveur renvoie parfois projectId sous forme de chaîne.
        // On l'accepte pour éviter d'ouvrir le projet avec l'id 0.
        const ProjectId projectId = jsonValueToInt(payload.value("projectId"), -1);
        if (projectId < 0) {
            emit networkError("joined sans projectId valide");
            return;
        }

        const int mapWidthPx = payload.value("mapWidthPx").toInt(1500);
        const int mapHeightPx = payload.value("mapHeightPx").toInt(1500);
        const int scaleMeters = payload.value("scaleMeters").toInt(1);
        const int scalePixels = payload.value("scalePixels").toInt(1);
        const QJsonArray history = payload.value("history").toArray();
        const ProjectRole role = roleFromString(payload.value("role").toString("viewer"));
        emit projectOpened(projectId, role, mapWidthPx, mapHeightPx, scaleMeters, scalePixels, history);
        return;
    }

    // ------------------------------------------------------------------------
    // Snapshot lecture seule reçu pour l'export depuis la page projets
    // ------------------------------------------------------------------------
    if (type == "res.project.export_snapshot") {
        const ProjectId projectId = jsonValueToInt(payload.value("projectId"), -1);
        if (projectId < 0) {
            emit networkError("snapshot export sans projectId valide");
            return;
        }

        const int mapWidthPx = payload.value("mapWidthPx").toInt(1500);
        const int mapHeightPx = payload.value("mapHeightPx").toInt(1500);
        const int scaleMeters = payload.value("scaleMeters").toInt(1);
        const int scalePixels = payload.value("scalePixels").toInt(1);
        const QJsonArray history = payload.value("history").toArray();
        const ProjectRole role = roleFromString(payload.value("role").toString("viewer"));
        const QString name = payload.value("name").toString(QStringLiteral("Projet %1").arg(projectId));

        emit projectExportSnapshotReceived(projectId, name, role, mapWidthPx, mapHeightPx, scaleMeters, scalePixels, history);
        return;
    }

    // ------------------------------------------------------------------------
    // Renommage confirmé
    // ------------------------------------------------------------------------
    if (type == "res.project.renamed"){
        bool success = payload.value("success_state").toBool(false);
        emit projectRenamed(success);
        return;
    }

    // ------------------------------------------------------------------------
    // duplication confirmé
    // ------------------------------------------------------------------------
    if(type == "res.project.duplicated"){
        bool success = payload.value("success_state").toBool(false);
        emit projectDuplicated(success);
        return;
    }



    // ------------------------------------------------------------------------
    // Génération d'un code de partage réussie
    // ------------------------------------------------------------------------
    if (type == "res.project.shared"){
        QString code = payload.value("code").toString();
        emit shareCodeGenerated(code);
        return;
    }

    // ------------------------------------------------------------------------
    // Un utilisateur a rejoint un projet via un code
    // ------------------------------------------------------------------------
    if (type == "member.joined"){
        // On recharge la liste des projets pour refléter immédiatement le changement
        sendRequest_projectlist();
        return;
    }

    // ========================================================================
    // Réponses liées aux permissions des membres
    // ========================================================================

    // ------------------------------------------------------------------------
    // Liste des membres d'un projet reçue
    // ------------------------------------------------------------------------
    if(type == "res.project.members.list_ok"){
        if (!payload.contains("membersList") || !payload.value("membersList").isArray()) {
            emit networkError("Réponse members_list_ok invalide : members list absent");
            return;
        }

        const QJsonArray arr = payload.value("membersList").toArray();

        // On remplace entièrement l'état local par la réponse du serveur
        members.clear();

        std::vector<ProjectMember> res;
        res.reserve(arr.size());

        for (const auto& data : arr) {
            if (!data.isObject()) {
                continue;
            }
            QJsonObject obj = data.toObject();

            ProjectMember member;
            member.userId = jsonValueToInt(obj.value("userId"), -1);
            if (member.userId < 0) {
                continue;
            }

            member.username = obj.value("username").toString();
            member.role = roleFromString(obj.value("role").toString());

            // Double stockage : accès rapide local + transmission à l'interface
            members.emplace(member.userId, member);
            res.push_back(member);
        }

        emit membersListReceived(res);
        return;
    }

    // ------------------------------------------------------------------------
    // Changement de rôle d'un membre confirmé
    // ------------------------------------------------------------------------
    if(type == "res.project.member.role_updated"){
        bool success = payload.value("success_state").toBool(false);
        qDebug() << "Parsed update role member success =" << success;
        emit memberRoleUpdated(success);
        return;
    }

    // ------------------------------------------------------------------------
    // Suppression d'un membre confirmée
    // ------------------------------------------------------------------------
    if(type == "res.project.member.removed"){
        bool success = payload.value("success_state").toBool(false);
        qDebug() << "Parsed remove role member success =" << success;
        emit memberRemoved(success);
        return;
    }

    // ------------------------------------------------------------------------
    // Suppression d'un membre confirmée (quitter le projet)
    // ------------------------------------------------------------------------
    if(type == "res.project.member.left"){
        bool success = payload.value("success_state").toBool(false);
        qDebug() << "Parsed remove role member success =" << success;
        emit memberRemoved(success);                                                //CUSTOM SIGNAL FOR LEAVING TODO
        return;
    }




    // ========================================================================
    // evenements pour synchroniser tous les membres des projets
    // ========================================================================


    // ------------------------------------------------------------------------
    // Mets a jour la liste des projets
    // ------------------------------------------------------------------------

    if (type == "evt.project.list.changed") {
        const ProjectId changedProjectId = jsonValueToInt(payload.value("projectId"), -1);
        const QString action = payload.value("action").toString();
        emit projectListChanged(changedProjectId, action);
        sendRequest_projectlist();
        return;
    }

    // ------------------------------------------------------------------------
    // Mets a jour la liste des membres
    // ------------------------------------------------------------------------

    if (type == "evt.project.members.updated") {

        std::vector<ProjectMember> members;
        QJsonArray arr = payload["members"].toArray();

        for (const QJsonValue& value : arr) {
            QJsonObject obj = value.toObject();

            ProjectMember member;
            member.userId = jsonValueToInt(obj["userId"], -1);
            if (member.userId < 0) {
                continue;
            }

            member.username = obj["username"].toString();
            member.role = roleFromString(obj["role"].toString());

            members.push_back(member);
        }

        emit membersListReceived(members);
        return;
    }

    // ------------------------------------------------------------------------
    // Notifie que le rôle d'un membre a changé (important pour editeur -> viewer en direct)
    // ------------------------------------------------------------------------

    if (type == "evt.project.member.role_changed") {

        ProjectId projectId = payload["projectId"].toInt();
        UserId userId = payload["userId"].toInt();
        ProjectRole newRole = roleFromString(payload["newRole"].toString());

        emit onLiveRoleChanged_signal(projectId, userId, newRole);
    }

}
