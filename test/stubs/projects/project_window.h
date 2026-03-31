#ifndef PROJET_WINDOW_H
#define PROJET_WINDOW_H

#include <QMainWindow>
#include <QString>
#include <QWebSocket>

class GestionProjets : public QMainWindow {
public:
    explicit GestionProjets(QWebSocket* webSocket, int userId, const QString& username, QWidget* parent = nullptr)
        : QMainWindow(parent), m_webSocket(webSocket), m_userId(userId), m_username(username) {}

    QWebSocket* socket() const { return m_webSocket; }
    int userId() const { return m_userId; }
    QString username() const { return m_username; }

private:
    QWebSocket* m_webSocket;
    int m_userId;
    QString m_username;
};

#endif
