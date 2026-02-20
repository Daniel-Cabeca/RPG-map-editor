#pragma once

#include <QObject>
#include <QUrl>
#include <QVariantMap>
#include <QWebSocket>

class WsClient : public QObject {
    Q_OBJECT
    Q_PROPERTY(QUrl url READ url WRITE setUrl NOTIFY urlChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit WsClient(QObject* parent = nullptr);

    QUrl url() const { return m_url; }
    void setUrl(const QUrl& u);

    bool connected() const { return m_connected; }
    QString lastError() const { return m_lastError; }

    Q_INVOKABLE void connectToServer();
    Q_INVOKABLE void disconnectFromServer();

    Q_INVOKABLE void joinProject(const QString& projectId);
    Q_INVOKABLE void sendStroke(const QString& projectId, const QString& layerId, const QVariantMap& strokeData);

signals:
    void urlChanged();
    void connectedChanged();
    void lastErrorChanged();

    void messageReceived(const QVariantMap& msg);
    void joinedProject(const QString& projectId, quint64 currentSeq, int eventCount);
    void strokeReceived(const QVariantMap& updatePayload);

private:
    void sendMessage(const QString& type, const QVariantMap& payload);

    QWebSocket m_ws;
    QUrl m_url;
    bool m_connected{false};
    QString m_lastError;
    quint64 m_nextRequestId{1};
};

