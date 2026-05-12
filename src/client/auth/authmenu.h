#ifndef AUTHMENU_H
#define AUTHMENU_H

#include <QMainWindow>
#include <QShowEvent>
#include <QUrl>
#include <QAbstractSocket>
#include <QtWebSockets/QWebSocket>

QT_BEGIN_NAMESPACE
namespace Ui {
class AuthMenu;
}
QT_END_NAMESPACE

class AuthMenu : public QMainWindow
{
    Q_OBJECT

public:
    AuthMenu(QWidget *parent = nullptr);
    ~AuthMenu();

    void reconnectToSelectedServer();

protected:
    void showEvent(QShowEvent *event) override;

private slots:
    void on_login_clicked();
    void on_signup_clicked();
    void on_ipDefaultSwitch_toggled(bool checked);

private:
    Ui::AuthMenu *ui;
    QWebSocket m_webSocket;

    QString pseudo;
    QString password;
    const QString condition_member = "doit comprendre entre 3 et 15 caractères (insensible à la casse)";
    const QString condition_member2 = "doit comprendre au moins 4 caractères";
    const QString serv_error = "Pas de connexion au serveur";
    int condition = 0;

    const QString default_server_host = "127.0.0.1";
    static constexpr int default_server_port = 9002;
    QUrl m_currentServerUrl;
    QString m_pendingRequestType;
    bool m_startingNewConnection = false;

    void onConnected();
    void onSocketError(QAbstractSocket::SocketError error);
    void onTextMessageReceived(QString message);
    void updateCredentialsFromUi();
    int check_condition();
    void sendSignUpRequest();
    void sendLoginRequest();
    void sendRequest(const QString& type);
    QString selectedServerHost() const;
    QUrl selectedServerUrl() const;
    bool isUsableServerUrl(const QUrl& url) const;
    bool ensureSocketReady(const QString& requestType);
    void setServerStatus(const QString& message, const QString& color);
};

#endif // AUTHMENU_H
