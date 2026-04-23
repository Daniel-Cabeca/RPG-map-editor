#ifndef TEST_CLIENT_AUTH_STUBS_PROJECT_WINDOW_H
#define TEST_CLIENT_AUTH_STUBS_PROJECT_WINDOW_H

#include <QMainWindow>
#include <QString>
#include <QtWebSockets/QWebSocket>

class GestionProjets : public QMainWindow
{
public:
    explicit GestionProjets(QWebSocket* webSocket,
                            int userId,
                            const QString& username,
                            QWidget* parent = nullptr)
        : QMainWindow(parent)
        , m_webSocket(webSocket)
        , m_userId(userId)
        , m_username(username)
    {
    }

    QWebSocket* socket() const { return m_webSocket; }
    int userId() const { return m_userId; }
    QString username() const { return m_username; }

private:
    QWebSocket* m_webSocket = nullptr;
    int m_userId = -1;
    QString m_username;
};

#endif // TEST_CLIENT_AUTH_STUBS_PROJECT_WINDOW_H
