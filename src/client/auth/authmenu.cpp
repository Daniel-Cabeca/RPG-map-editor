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
#include <QTimer>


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
    ui->serverIpInput->setToolTip("Sélectionner une adresse IP valide, p.ex.: 127.0.0.1, 192.168.1.34, 192.168.1.34:9002 ou ws://192.168.1.34:9002");

    // Autorise le retour à la ligne pour les labels de conditions
    ui->label_condition->setWordWrap(true);
    ui->label_condition_2->setWordWrap(true);
    ui->serverConnectionStatus->setWordWrap(true);

    // Affiche dès le départ les contraintes de validation
    ui->label_condition->setText(condition_member);
    ui->label_condition_2->setText(condition_member2);

    // Par défaut, le client utilise 127.0.0.1:9002 et le champ reste grisé.
    ui->ipDefaultSwitch->setChecked(true);
    ui->serverIpInput->setText(default_server_host);
    ui->serverIpInput->setEnabled(false);
    setServerStatus(
        QStringLiteral("Connexion au serveur ") + selectedServerUrl().toString() + QStringLiteral(" ..."),
        QStringLiteral("orange")
    );

    // Place le curseur directement dans le champ pseudo
    ui->pseudo->setFocus();

    // Lie les signaux du WebSocket aux méthodes de traitement locales
    connect(&m_webSocket, &QWebSocket::connected, this, &AuthMenu::onConnected);
    
    #if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        connect(&m_webSocket, &QWebSocket::errorOccurred, this, &AuthMenu::onSocketError);
    #else
        connect(&m_webSocket,
                qOverload<QAbstractSocket::SocketError>(&QWebSocket::error),
                this,
                &AuthMenu::onSocketError);
    #endif

    connect(&m_webSocket, &QWebSocket::textMessageReceived, this, &AuthMenu::onTextMessageReceived);
    connect(ui->serverIpInput, &QLineEdit::editingFinished, this, [this]() {
        if (!ui->ipDefaultSwitch->isChecked()) {
            reconnectToSelectedServer();
        }
    });

    // Tente immédiatement une connexion au serveur par défaut
    reconnectToSelectedServer();
}

AuthMenu::~AuthMenu() {
    delete ui;
}

void AuthMenu::setServerStatus(const QString& message, const QString& color) {
    ui->serverConnectionStatus->setText(message);
    ui->serverConnectionStatus->setStyleSheet(QStringLiteral("color: ") + color + QStringLiteral(";"));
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
    QString server = selectedServerHost().trimmed();
    if (server.isEmpty()) {
        server = default_server_host;
    }

    // Le champ accepte volontairement plusieurs formes pour éviter les erreurs
    // côté utilisateur :
    //   192.168.1.34
    //   192.168.1.34:9002
    //   ws://192.168.1.34:9002
    QUrl url;
    if (server.startsWith("ws://", Qt::CaseInsensitive)
        || server.startsWith("wss://", Qt::CaseInsensitive)) {
        url = QUrl(server);
    } else {
        url = QUrl(QString("ws://%1").arg(server));
    }

    if (url.port(-1) == -1) {
        url.setPort(default_server_port);
    }

    if (url.path().isEmpty()) {
        url.setPath(QStringLiteral("/"));
    }

    return url;
}

bool AuthMenu::isUsableServerUrl(const QUrl& url) const {
    return url.isValid()
        && !url.scheme().isEmpty()
        && (url.scheme() == QStringLiteral("ws") || url.scheme() == QStringLiteral("wss"))
        && !url.host().isEmpty()
        && url.port(-1) > 0;
}

bool AuthMenu::ensureSocketReady(const QString& requestType) {
    const QUrl targetUrl = selectedServerUrl();

    if (!isUsableServerUrl(targetUrl)) {
        m_pendingRequestType.clear();
        setServerStatus(QStringLiteral("Adresse serveur invalide."), QStringLiteral("red"));
        QMessageBox::warning(
            this,
            "Adresse serveur invalide",
            "Entre une adresse comme 192.168.1.34 ou 192.168.1.34:9002."
        );
        return false;
    }

    const bool alreadyConnected = (m_webSocket.state() == QAbstractSocket::ConnectedState);
    const bool sameServer = (m_currentServerUrl == targetUrl);

    if (alreadyConnected && sameServer) {
        return true;
    }

    m_pendingRequestType = requestType;
    setServerStatus(
        QStringLiteral("Connexion au serveur ") + targetUrl.toString() + QStringLiteral(" ..."),
        QStringLiteral("orange")
    );

    if (!sameServer || m_webSocket.state() != QAbstractSocket::ConnectingState) {
        reconnectToSelectedServer();
    }

    return false;
}

void AuthMenu::sendSignUpRequest() {
    if (!ensureSocketReady("req.auth.signup")) {
        return;
    }

    sendRequest("req.auth.signup");
}

void AuthMenu::sendLoginRequest() {
    if (!ensureSocketReady("req.auth.login")) {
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
    // Le pseudo est normalisé en minuscules pour rendre la connexion insensible à la casse côté client
    pseudo = ui->pseudo->text().toLower();
    password = ui->password->text();
}

void AuthMenu::reconnectToSelectedServer() {
    const QUrl targetUrl = selectedServerUrl();

    if (!isUsableServerUrl(targetUrl)) {
        setServerStatus(QStringLiteral("Adresse serveur invalide."), QStringLiteral("red"));
        return;
    }

    if (m_webSocket.state() == QAbstractSocket::ConnectedState &&
        m_currentServerUrl == targetUrl) {
        return;
    }

    setServerStatus(
        QStringLiteral("Connexion au serveur ") + targetUrl.toString() + QStringLiteral(" ..."),
        QStringLiteral("orange")
    );

    m_currentServerUrl = targetUrl;

    if (m_webSocket.state() != QAbstractSocket::UnconnectedState) {
        // On ignore les éventuels signaux d'erreur produits par 
        // l'abandon de l'ancienne tentative de connexion.
        m_startingNewConnection = true;
        m_webSocket.abort();
        QTimer::singleShot(0, this, [this]() {m_startingNewConnection = false;});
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
    } else if (ui->serverIpInput->text().trimmed().isEmpty()
               || ui->serverIpInput->text().trimmed() == default_server_host) {
        ui->serverIpInput->setText(QString());
        ui->serverIpInput->setPlaceholderText("Adresse IP du serveur");
        ui->serverIpInput->setFocus();
    }
}

// ============================================================================
// Callbacks WebSocket
// ============================================================================

void AuthMenu::onConnected() {
    std::cout << "Connecté au serveur sur "
              << m_currentServerUrl.toString().toStdString()
              << " !" << std::endl;

    setServerStatus(
        QStringLiteral("Connecté au serveur ") + m_currentServerUrl.toString(),
        QStringLiteral("green")
    );

    if (!m_pendingRequestType.isEmpty()) {
        const QString requestType = m_pendingRequestType;
        m_pendingRequestType.clear();
        sendRequest(requestType);
    }
}

void AuthMenu::onSocketError(QAbstractSocket::SocketError error) {
    Q_UNUSED(error);

    if (m_startingNewConnection) {
        return;
    }

    const QString details = m_webSocket.errorString().isEmpty()
        ? serv_error
        : m_webSocket.errorString();

    const bool requestWasWaiting = !m_pendingRequestType.isEmpty();
    m_pendingRequestType.clear();

    setServerStatus(
        QStringLiteral("La connexion avec le serveur ")
            + m_currentServerUrl.toString()
            + QStringLiteral(" a échoué : ")
            + details,
        QStringLiteral("red")
    );

    if (requestWasWaiting) {
        QMessageBox::warning(
            this,
            "Erreur de connexion",
            QStringLiteral("Impossible de joindre le serveur ") + m_currentServerUrl.toString()
            + QStringLiteral("\n\nVérifie l'adresse IP, le port 9002, le pare-feu et que les deux PC sont sur le même réseau.")
        );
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

    // std::cout << "Message du serveur : " << message.toStdString() << std::endl;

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
