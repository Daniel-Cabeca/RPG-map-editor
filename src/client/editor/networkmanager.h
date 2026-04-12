#ifndef NETWORKMANAGER_H
#define NETWORKMANAGER_H

#include <QObject>
#include <QtWebSockets/QWebSocket>
#include <qjsonarray.h>
#include <qjsonobject.h>

class NetworkManager : public QObject {
    Q_OBJECT
public:
    explicit NetworkManager(QObject *parent = nullptr);
    QWebSocket* ws() const;
    void setWs(QWebSocket* newWs);

protected:
    QWebSocket* m_ws;
};

#endif
