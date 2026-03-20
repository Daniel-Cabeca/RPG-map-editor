#include "authmenu.h"
#include "projects/project_window.h"

#include "./ui_authmenu.h"

#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScreen>
#include <iostream>

AuthMenu::AuthMenu(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::AuthMenu)
{
    ui->setupUi(this);

    resize(800, 600);
    setMinimumSize(800, 600);

    ui->pseudo->setMinimumHeight(38);
    ui->password->setMinimumHeight(38);
    ui->login->setMinimumHeight(36);
    ui->signup->setMinimumHeight(36);

    ui->pseudo->setPlaceholderText("Pseudonyme");
    ui->password->setPlaceholderText("Mot de passe");

    ui->label_condition->setWordWrap(true);
    ui->label_condition_2->setWordWrap(true);
    ui->label_condition->setText(condition_member);
    ui->label_condition_2->setText(condition_member2);

    ui->pseudo->setFocus();

    connect(&m_webSocket, &QWebSocket::connected, this, &AuthMenu::onConnected);
    connect(&m_webSocket, &QWebSocket::textMessageReceived, this, &AuthMenu::onTextMessageReceived);

    m_webSocket.open(QUrl("ws://127.0.0.1:9002"));
}

AuthMenu::~AuthMenu()
{
    delete ui;
}

void AuthMenu::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);

    QScreen *currentScreen = screen();
    if (!currentScreen) {
        currentScreen = QGuiApplication::primaryScreen();
    }

    if (!currentScreen) {
        return;
    }

    const QRect availableGeometry = currentScreen->availableGeometry();
    const QRect windowGeometry = frameGeometry();
    move(availableGeometry.center() - windowGeometry.center());
}

void AuthMenu::sendRequest(const QString& type)
{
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

void AuthMenu::sendSignUpRequest()
{
    if (!m_webSocket.isValid()) {
        return;
    }

    sendRequest("req.auth.signup");
}

void AuthMenu::sendLoginRequest()
{
    if (!m_webSocket.isValid()) {
        return;
    }

    sendRequest("req.auth.login");
}

int AuthMenu::check_condition()
{
    click();

    if (pseudo.toStdString().length() < 3 || pseudo.toStdString().length() > 15) {
        ui->label_condition->setText(condition_member);
        ui->label_condition->setStyleSheet("color: red;");
        ui->label_condition_2->setText(condition_member2);
        ui->label_condition_2->setStyleSheet("");
        return 1;
    }

    ui->label_condition->setText(condition_member);
    ui->label_condition->setStyleSheet("color: green;");

    if (password.toStdString().length() < 4) {
        ui->label_condition_2->setText(condition_member2);
        ui->label_condition_2->setStyleSheet("color: red;");
        return 2;
    }

    ui->label_condition_2->setText(condition_member2);
    ui->label_condition_2->setStyleSheet("color: green;");
    return 0;
}

void AuthMenu::click()
{
    pseudo = ui->pseudo->text().toLower();
    password = ui->password->text();
}

void AuthMenu::on_login_clicked()
{
    if ((condition = check_condition()) == 0) {
        sendLoginRequest();
    }
}

void AuthMenu::on_signup_clicked()
{
    if ((condition = check_condition()) == 0) {
        sendSignUpRequest();
    }
}

void AuthMenu::onConnected()
{
    std::cout << "Connecté au serveur Boost sur le port 9002 !" << std::endl;
}

void AuthMenu::onTextMessageReceived(QString message)
{
    QJsonDocument doc = QJsonDocument::fromJson(message.toUtf8());
    if (doc.isNull() || !doc.isObject()) {
        std::cout << "Erreur : Message reçu invalide (pas du JSON)" << std::endl;
        return;
    }

    QJsonObject root = doc.object();
    QString type = root["type"].toString();
    QJsonObject payload = root["payload"].toObject();

    std::cout << "Message du serveur : " << message.toStdString() << std::endl;

    if (type == "res.auth.signup_ok") {
        sendLoginRequest();
    }
    else if (type == "res.auth.login_ok") {
        ui->label_condition->setStyleSheet("color: green;");
        ui->label_condition->setText("Connexion réussie !");

        int userId = payload["userId"].toInt();

        // FIX: on passe aussi le pseudo pour que GestionProjets puisse
        // l'injecter dans MainWindow via setMyUserId()
        GestionProjets *menu = new GestionProjets(&m_webSocket, userId, pseudo, this);
        menu->setAttribute(Qt::WA_DeleteOnClose, true);

        connect(menu, &QObject::destroyed, this, [this]() {
            this->show();
        });

        this->hide();
        menu->show();
    }
    else if (type == "err.auth") {
        QString errorMsg = payload["message"].toString();
        ui->label_condition->setStyleSheet("color: red;");
        ui->label_condition_2->setStyleSheet("color: red;");
        ui->label_condition->setText("Erreur : " + errorMsg);
        ui->label_condition_2->setText("Erreur : " + errorMsg);
    }
}