#include "authmenu.h"
#include "projects/project_window.h"

#include "./ui_authmenu.h"
#include <iostream> //only temporary for debugging !!!
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

AuthMenu::AuthMenu(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::AuthMenu)
{
    ui->setupUi(this);
    ui->centralwidget->setStyleSheet(R"(
    QWidget#centralwidget {
        background-color: qlineargradient(spread:pad, x1:0, y1:0, x2:1, y2:1,
                                          stop:0 #bdc3c7, stop:1 #ffffff);
    }
    QLabel {
        color: #2c3e50;
    }
    QPushButton {
        color: #2c3e50;
        border-radius: 8px;
        padding: 8px;
    }
    QPushButton:hover {
        background-color: #2c3e50;
        color: white;
    }
    QLineEdit {
        color: #2c3e50;
        selection-background-color: #3498db;

    }
    QLineEdit:focus {
        color: white;
        background-color: #34495e;
        border: 2px solid #3498db;
    }
)");
    connect(&m_webSocket, &QWebSocket::connected, this, &AuthMenu::onConnected);
    connect(&m_webSocket, &QWebSocket::textMessageReceived, this, &AuthMenu::onTextMessageReceived);

    // Open the connection to the server
    m_webSocket.open(QUrl("ws://127.0.0.1:9002"));
}

AuthMenu::~AuthMenu()
{
    delete ui;
}

void AuthMenu::sendRequest(const QString& type){
    QJsonObject payload;
    payload["username"] = pseudo;
    payload["password"] = password;

    QJsonObject root;
    root["type"] = type;
    root["payload"] = payload;
    root["requestId"] = 1;

    QJsonDocument doc(root);
    m_webSocket.sendTextMessage(doc.toJson(QJsonDocument::Compact));
}

void AuthMenu::sendSignUpRequest() {
    if (!m_webSocket.isValid()) return;
    sendRequest("req.auth.signup");


}
void AuthMenu::sendLoginRequest(){
    if (!m_webSocket.isValid()) return;

    sendRequest("req.auth.login");
}

int AuthMenu::check_condition(){
    click();
    // check basic pseudonym restriction
    if(pseudo.toStdString().length() < 3 or pseudo.toStdString().length() > 15){
        ui->label_condition->setText(condition_member);
        ui->label_condition->setStyleSheet("color: red;");
        return 1;
    }
    else{
        ui->label_condition->setText(condition_member);
        ui->label_condition->setStyleSheet("color: green;");
        // check basic password restriction
        if (password.toStdString().length() < 4){
            ui->label_condition_2->setText(condition_member2);
            ui->label_condition_2->setStyleSheet("color: red;");
            return 2;
        }
        ui->label_condition_2->setText(condition_member2);
        ui->label_condition_2->setStyleSheet("color: green;");
        return 0;
    }
}

void AuthMenu::click(){
    pseudo = ui->pseudo->text().toLower();
    password = ui->password->text();
}

void AuthMenu::on_login_clicked()
{

    if ((condition = check_condition()) == 0){
        // Send request to server
        sendLoginRequest();
    }
    return;
}

void AuthMenu::on_signup_clicked()
{
    if ((condition = check_condition()) == 0){
        // Send request to server
        sendSignUpRequest();
    }
    return;
}

void AuthMenu::onConnected(){
    // for debugging purposes
    std::cout << "Connecté au serveur Boost sur le port 9002 !" << std::endl;
}

void AuthMenu::onTextMessageReceived(QString message) {
    // Converts received text to a JSON object
    QJsonDocument doc = QJsonDocument::fromJson(message.toUtf8());
    if (doc.isNull() || !doc.isObject()) {
        // Message is invalid (not JSON) (debug)
        std::cout << "Erreur : Message reçu invalide (pas du JSON)" << std::endl;
        return;
    }

    QJsonObject root = doc.object();
    QString type = root["type"].toString();
    QJsonObject payload = root["payload"].toObject();

    // Recevied message (for debugging)
    std::cout << "Message du serveur : " << message.toStdString() << std::endl;

    // Successfully signed up
    if (type == "res.auth.signup_ok") {
        sendLoginRequest();
    }

    // Successfully logged in
    else if (type == "res.auth.login_ok") {
        ui->label_condition->setStyleSheet("color: green;");
        ui->label_condition->setText("Connexion réussie !");

        int userId = payload["userId"].toInt();
        // On relie la page d'authentification au menu principal :
        GestionProjets *menu = new GestionProjets(&m_webSocket, userId, this); // parent = AuthMenu
        menu->setAttribute(Qt::WA_DeleteOnClose, true);

        // Quand le menu de projets se ferme (logout / fermeture), on ré-affiche l'auth
        connect(menu, &QObject::destroyed, this, [this]() {
            this->show();
        });

        this->hide();   // on cache au lieu de close()
        menu->show();
        
    }

    // In case of an error
    else if (type == "err.auth") {
        QString errorMsg = payload["message"].toString();
        ui->label_condition->setStyleSheet("color: red;");
        ui->label_condition_2->setStyleSheet("color: red;");
        ui->label_condition->setText("Erreur : " + errorMsg);
        ui->label_condition_2->setText("Erreur : " + errorMsg);

    }
}
