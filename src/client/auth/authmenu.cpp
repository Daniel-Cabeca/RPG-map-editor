#include "authmenu.h"
#include "projects/project_window.h"
#include "./ui_authmenu.h"

#include <iostream>

#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QScreen>
#include <QAbstractSocket>


// ============================================================================
// Construction / destruction de la fenêtre d'authentification
// ============================================================================

AuthMenu::AuthMenu(QWidget *parent) : QMainWindow(parent), ui(new Ui::AuthMenu) {
    // Initialise les widgets générés depuis authmenu.ui
    ui->setupUi(this);

    // Définit une taille de base fixe/minimale pour garder une interface lisible
    resize(800, 600);
    setMinimumSize(800, 600);

    // Ajuste la hauteur minimale des champs et boutons principaux
    ui->pseudo->setMinimumHeight(38);
    ui->password->setMinimumHeight(38);
    ui->login->setMinimumHeight(36);
    ui->signup->setMinimumHeight(36);
    ui->ipDefaultSwitch->setMinimumHeight(36);
    ui->serverIpInput->setMinimumHeight(36);

    // Texte indicatif affiché dans les champs de saisie (username & password)
    ui->pseudo->setPlaceholderText("Pseudonyme");
    ui->password->setPlaceholderText("Mot de passe");
    ui->serverIpInput->setPlaceholderText(default_server_host);
    ui->serverIpInput->setToolTip("Sélectionner une adresse IP valide");

    // Autorise le retour à la ligne pour les labels de conditions
    ui->label_condition->setWordWrap(true);
    ui->label_condition_2->setWordWrap(true);

    // Affiche dès le départ les contraintes de validation
    ui->label_condition->setText(condition_member);
    ui->label_condition_2->setText(condition_member2);

    // Par défaut, le client utilise 127.0.0.1:9002 et le champ reste grisé.
    ui->ipDefaultSwitch->setChecked(true);
    ui->serverIpInput->setText(default_server_host);
    ui->serverIpInput->setEnabled(false);

    // Place le curseur directement dans le champ pseudo
    ui->pseudo->setFocus();

    // Lie les signaux du WebSocket aux méthodes de traitement locales
    connect(&m_webSocket, &QWebSocket::connected, this, &AuthMenu::onConnected);
    connect(&m_webSocket, &QWebSocket::textMessageReceived, this, &AuthMenu::onTextMessageReceived);

    // Tente immédiatement une connexion au serveur par défaut
    reconnectToSelectedServer();
}

AuthMenu::~AuthMenu() {
    delete ui;
}

// ============================================================================
// Gestion de l'affichage de la fenêtre
// ============================================================================

void AuthMenu::showEvent(QShowEvent *event) {
    // Laisse d'abord Qt exécuter le comportement standard d'affichage
    QMainWindow::showEvent(event);

    // Récupère l'écran sur lequel la fenêtre doit apparaître
    QScreen *currentScreen = screen();
    if (!currentScreen) {
        currentScreen = QGuiApplication::primaryScreen();
    }

    // Si aucun écran n'est disponible, on ne fait rien
    if (!currentScreen) {
        return;
    }

    // Centre la fenêtre dans la zone disponible de l'écran
    const QRect availableGeometry = currentScreen->availableGeometry();
    const QRect windowGeometry = frameGeometry();
    move(availableGeometry.center() - windowGeometry.center());
}

// ============================================================================
// Envoi des requêtes d'authentification au serveur
// ============================================================================

void AuthMenu::sendRequest(const QString& type) {
    // Construit le payload commun aux requêtes login/signup
    QJsonObject payload;
    payload["username"] = pseudo;
    payload["password"] = password;

    // Construit le message JSON complet attendu par le serveur
    QJsonObject root;
    root["type"] = type;
    root["payload"] = payload;
    root["requestId"] = 1;

    // Sérialise le JSON puis l'envoie via WebSocket
    QJsonDocument doc(root);
    m_webSocket.sendTextMessage(doc.toJson(QJsonDocument::Compact));
}

QString AuthMenu::selectedServerHost() const {
    if (ui->ipDefaultSwitch->isChecked()) {
        return default_server_host;
    }

    const QString customHost = ui->serverIpInput->text().trimmed();
    return customHost.isEmpty() ? default_server_host : customHost;
}

QUrl AuthMenu::selectedServerUrl() const {
    return QUrl(QString("ws://%1:%2").arg(selectedServerHost()).arg(default_server_port));
}

bool AuthMenu::ensureSocketReady(const QString& requestType) {
    const QUrl targetUrl = selectedServerUrl();
    const bool alreadyConnected = (m_webSocket.state() == QAbstractSocket::ConnectedState);
    const bool sameServer = (m_currentServerUrl == targetUrl);

    if (alreadyConnected && sameServer) {
        return true;
    }

    m_pendingRequestType = requestType;

    if (!sameServer || m_webSocket.state() != QAbstractSocket::ConnectingState) {
        reconnectToSelectedServer();
    }

    return false;
}

void AuthMenu::sendSignUpRequest() {
    if (!ensureSocketReady("req.auth.signup")) {
        QMessageBox::warning(this, "Erreur", serv_error);
        return;
    }

    sendRequest("req.auth.signup");
}

void AuthMenu::sendLoginRequest() {
    if (!ensureSocketReady("req.auth.login")) {
        QMessageBox::warning(this, "Erreur", serv_error);
        return;
    }

    sendRequest("req.auth.login");
}

// ============================================================================
// Lecture des champs et validation locale des entrées utilisateur
// ============================================================================

int AuthMenu::check_condition() {
    // Met à jour les attributs pseudo/password à partir des champs de l'interface
    updateCredentialsFromUi();

    // Vérifie la longueur du pseudonyme
    if (pseudo.toStdString().length() < 3 || pseudo.toStdString().length() > 15) {
        ui->label_condition->setText(condition_member);
        ui->label_condition->setStyleSheet("color: red;");

        // Le mot de passe n'est pas forcément en erreur ici : on remet son label à l'état neutre
        ui->label_condition_2->setText(condition_member2);
        ui->label_condition_2->setStyleSheet("");
        return 1;
    }

    // Si le pseudo est valide, on l'indique en vert
    ui->label_condition->setText(condition_member);
    ui->label_condition->setStyleSheet("color: green;");

    // Vérifie la longueur minimale du mot de passe
    if (password.toStdString().length() < 4) {
        ui->label_condition_2->setText(condition_member2);
        ui->label_condition_2->setStyleSheet("color: red;");
        return 2;
    }

    // Si tout est valide, les deux conditions passent en vert
    ui->label_condition_2->setText(condition_member2);
    ui->label_condition_2->setStyleSheet("color: green;");
    return 0;
}

// Copie les valeurs de l’UI dans les attributs pseudo et password
void AuthMenu::updateCredentialsFromUi() {
    // Le pseudo est normalisé en minuscules pour rendre la connexion
    // insensible à la casse côté client
    pseudo = ui->pseudo->text().toLower();
    password = ui->password->text();
}

void AuthMenu::reconnectToSelectedServer() {
    const QUrl targetUrl = selectedServerUrl();

    if (m_webSocket.state() == QAbstractSocket::ConnectedState &&
        m_currentServerUrl == targetUrl) {
        return;
    }

    m_currentServerUrl = targetUrl;

    if (m_webSocket.state() != QAbstractSocket::UnconnectedState) {
        m_webSocket.abort();
    }

    m_webSocket.open(targetUrl);
}


// ============================================================================
// Slots associés aux boutons de l'interface
// ============================================================================

void AuthMenu::on_login_clicked() {
    // Envoie la demande de connexion uniquement si la validation locale réussit
    if ((condition = check_condition()) == 0) {
        sendLoginRequest();
    }
}

void AuthMenu::on_signup_clicked() {
    // Envoie la demande d'inscription uniquement si la validation locale réussit
    if ((condition = check_condition()) == 0) {
        sendSignUpRequest();
    }
}

void AuthMenu::on_ipDefaultSwitch_toggled(bool checked) {
    ui->serverIpInput->setEnabled(!checked);

    if (checked) {
        ui->serverIpInput->setText(default_server_host);
    }
}

// ============================================================================
// Callbacks WebSocket
// ============================================================================

void AuthMenu::onConnected() {
    std::cout << "Connecté au serveur Boost sur "
              << m_currentServerUrl.toString().toStdString()
              << " !" << std::endl;

    if (!m_pendingRequestType.isEmpty()) {
        const QString requestType = m_pendingRequestType;
        m_pendingRequestType.clear();
        sendRequest(requestType);
    }
}

void AuthMenu::onTextMessageReceived(QString message) {
    // Tente d'interpréter le message reçu comme un objet JSON
    QJsonDocument doc = QJsonDocument::fromJson(message.toUtf8());
    if (doc.isNull() || !doc.isObject()) {
        std::cout << "Erreur : Message reçu invalide (pas du JSON)" << std::endl;
        return;
    }

    QJsonObject root = doc.object();
    QString type = root["type"].toString();
    QJsonObject payload = root["payload"].toObject();

    std::cout << "Message du serveur : " << message.toStdString() << std::endl;

    // ------------------------------------------------------------------------
    // Cas 1 : inscription réussie
    // On enchaîne automatiquement avec une tentative de connexion
    // ------------------------------------------------------------------------

    if (type == "res.auth.signup_ok") {
        sendLoginRequest();
    }

    // ------------------------------------------------------------------------
    // Cas 2 : connexion réussie
    // On ouvre la fenêtre de gestion des projets et on masque celle-ci
    // ------------------------------------------------------------------------

    else if (type == "res.auth.login_ok") {
        ui->label_condition->setStyleSheet("color: green;");
        ui->label_condition->setText("Connexion réussie !");

        int userId = payload["userId"].toInt();

        // On transmet aussi le pseudo pour que la fenêtre suivante (gestion de projets)
        // puisse connaître l'identité de l'utilisateur connecté.
        GestionProjets *menu = new GestionProjets(&m_webSocket, userId, pseudo, this);
        menu->setAttribute(Qt::WA_DeleteOnClose, true);

        // Quand la fenêtre de gestion des projets est fermée,
        // on réaffiche la fenêtre d'authentification.
        connect(menu, &QObject::destroyed, this, [this]() {
            this->show();
        });

        this->hide();
        menu->show();
    }

    // ------------------------------------------------------------------------
    // Cas 3 : erreur d'authentification
    // On affiche le message d'erreur renvoyé par le serveur
    // ------------------------------------------------------------------------

    else if (type == "err.auth") {
        QString errorMsg = payload["message"].toString();
        ui->label_condition->setStyleSheet("color: red;");
        ui->label_condition_2->setStyleSheet("color: red;");
        ui->label_condition->setText("Erreur : " + errorMsg);
        ui->label_condition_2->setText("Erreur : " + errorMsg);
    }
}
