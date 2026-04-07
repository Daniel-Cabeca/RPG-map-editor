#ifndef AUTHMENU_H
#define AUTHMENU_H

#include <QMainWindow>
#include <QShowEvent>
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

protected:
    void showEvent(QShowEvent *event) override;

private slots:
    void on_login_clicked();
    void on_signup_clicked();

private:
    Ui::AuthMenu *ui;
    QWebSocket m_webSocket;

    QString pseudo;
    QString password;
    const QString condition_member = "doit comprendre entre 3 et 15 caractères (insensible à la casse)";
    const QString condition_member2 = "doit comprendre au moins 4 caractères";
    const QString serv_error = "Pas de connexion au serveur";
    int condition = 0;

    void onConnected();
    void onTextMessageReceived(QString message);
    void updateCredentialsFromUi();
    int check_condition();
    void sendSignUpRequest();
    void sendLoginRequest();
    void sendRequest(const QString& type);
};

#endif // AUTHMENU_H