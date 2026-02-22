#include "WsClient.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

WsClient::WsClient(QObject* parent) : QObject(parent) {
    connect(&m_ws, &QWebSocket::connected, this, [this]{
        m_connected = true;
        emit connectedChanged();
    });

    connect(&m_ws, &QWebSocket::disconnected, this, [this]{
        m_connected = false;
        emit connectedChanged();
    });

    connect(&m_ws, QOverload<QAbstractSocket::SocketError>::of(&QWebSocket::error), this, [this](QAbstractSocket::SocketError error){
        m_lastError = m_ws.errorString();
        emit lastErrorChanged();
    });

    connect(&m_ws, &QWebSocket::textMessageReceived, this, [this](const QString& txt){
        QJsonParseError err{};
        const auto doc = QJsonDocument::fromJson(txt.toUtf8(), &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject())
            return;

        const QVariantMap msg = doc.object().toVariantMap();
        emit messageReceived(msg);

        const QString type = msg.value("type").toString();
        const QVariantMap payload = msg.value("payload").toMap();

        if (type == "res.project.joined") {
            emit joinedProject(
                payload.value("projectId").toString(),
                payload.value("currentSeq").toULongLong(),
                payload.value("eventCount").toInt()
            );
            return;
        }

        if (type == "evt.pixel.update") {
            const QVariantMap payload = msg.value("payload").toMap();
            emit strokeReceived(payload);
        }

        if (type == "evt.pixel.stroke.applied") {
            // payload.stroke contient exactement ce que le client a envoyé
            const QVariantMap stroke = payload.value("stroke").toMap();
            emit strokeReceived(stroke);
            return;
        }
    });
}

void WsClient::setUrl(const QUrl& u) {
    if (m_url == u) return;
    m_url = u;
    emit urlChanged();
}

void WsClient::connectToServer() {
    if (m_url.isEmpty()) return;
    m_lastError.clear();
    emit lastErrorChanged();
    m_ws.open(m_url);
}

void WsClient::disconnectFromServer() {
    m_ws.close();
}

void WsClient::sendMessage(const QString& type, const QVariantMap& payload) {
    QVariantMap msg;
    msg["type"] = type;
    msg["requestId"] = QString::number(m_nextRequestId++);
    msg["timestamp"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    msg["payload"] = payload;

    const QJsonObject obj = QJsonObject::fromVariantMap(msg);
    m_ws.sendTextMessage(QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
}

void WsClient::sendStroke(const QString& projectId, const QString& layerId, const QVariantMap& strokeData){
    QVariantMap payload;
    payload["projectId"] = projectId;
    payload["layerId"] = layerId;
    payload["tool"] = "brush";
    payload["strokeId"] = QUuid::createUuid().toString(QUuid::WithoutBraces);


    payload["points"] = strokeData["points"];
    payload["color"] = strokeData["color"];
    payload["brush"] = strokeData["brush"];

    sendMessage("req.pixel.brush.stroke", payload);
}

void WsClient::joinProject(const QString& projectId) {
    QVariantMap payload;
    payload["projectId"] = projectId;
    sendMessage("req.project.join", payload);
}



