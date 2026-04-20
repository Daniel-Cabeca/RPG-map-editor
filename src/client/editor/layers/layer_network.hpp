/* Cette classe est responsable de la communication des layers entre le client et le serveur.
    -Permet de synchroniser les layers entre le client et le serveur.
    -Construire et envoyer des messages
    -Parser les messages recus du serveur
    -Apres parsing, les signaux sont emits et receptionners par mainwindow.cpp
*/

//CIPI a faire:
/* tu dois: 
    -rendre ce fichier independant de mainwindow
    -separer create et delete layer ( 1 methode = 1 action)
    -tu peux utiliser des helpers (n'hesite pas)
    -organiser le fichier de maniere clean et logique (tu peux voir exemple dans gestion_projets_basiques.cpp car c le meme style que tu dois employer)
    */

#ifndef LAYERNETWORK_H
#define LAYERNETWORK_H

#include <QObject>
#include <QJsonObject>
#include <QVariantMap>
#include <QImage>
#include <QWebSocket>
#include <QString>
#include "editor/layers/layerType.h"




class LayerNetwork : public QObject{
    Q_OBJECT

signals:
    void networkError(const QString& message);
    void layerCreatedReceived(int layerId, QString name, LayerType type);
    void layerDeletedReceived(int layerId);
    void layerRenamedReceived(int layerId, QString newName);
    void layerPriorityReceived(int layerId, int newIndex);
    void layerOffsetReceived(int layerId, int dx, int dy);
    void layerLockedReceived(int layerId, int userId, QString username);
    void layerUnlockedReceived(int layerId, int userId, bool forceUnlock);
    void layerVisibilityReceived(int layerId, bool visible);
    void layerBitmapReplaceReceived(int layerId, QString imagePngBase64);

private:
    QWebSocket* m_webSocket = nullptr;
        
    /* Envoie une requete au serveur */
    void sendRequest(const QString& name, const QJsonObject& payload);
      

public:
    LayerNetwork(QWebSocket* ws, QObject* parent = nullptr): m_webSocket(ws), QObject(parent) {}

    // //helper erreur websocket    le mieux implementer ici mais voir--> enensureServerConnection() dans mainwindow.h
    // bool ensureServerConnection();
    // void LayerNetwork::onServerDisconnected();


    
        // ===== CALQUES SYNC  =====

    // type d'envoi
    void sendMsgLayerCreationSuppr(const QString& action, int layerId, const QString& layerName = "", LayerType layerType = LayerType::unknown, const QJsonObject& deletedLayerSnapshot = QJsonObject());
    void sendMsgLayerPriority(int layerId, int newIndex, int oldIndex = -1);
    void sendMsgLayerOffset(int layerId, int offsetX, int offsetY, int oldOffsetX = std::numeric_limits<int>::min(), int oldOffsetY = std::numeric_limits<int>::min());
    void sendMsgLayerLock(int layerId);
    void sendMsgLayerUnlock(int layerId);
    void sendMsgLayerRename(int layerId, const QString& newName);
    void sendBitmapReplaceLayer(int layerId, const QString& imagePngBase64, const QJsonArray& undoCommands = QJsonArray());
    void sendLayerBitmapReplace(int layerId, const QImage& image, const QImage& previousImage = QImage());
    void sendLayerVisibility(int layerId, bool visible, int oldVisible = -1);






    // Réception/parsing
    void receivedMsgLayer(const QString& type, const QVariantMap& payload);
    void receiveLayerBitmapReplace(const QVariantMap& rawPayload);
    void receiveLayerVisibility(const QVariantMap& rawPayload);

};

#endif