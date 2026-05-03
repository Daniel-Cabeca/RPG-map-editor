#include "chatbox.h"
#include "ui_chatbox.h"
#include <QApplication>
#include <QLabel>
#include <QResizeEvent>
#include <QScrollBar>
#include <QTimer>

ChatBox::ChatBox(QWidget *parent) : QWidget(parent), ui(new Ui::ChatBox) {
    ui->setupUi(this);

    // Force le fond stylé sur les conteneurs critiques du chat pour éviter
    // que certains sous-widgets retombent sur le thème natif de l'OS
    this->setAttribute(Qt::WA_StyledBackground, true);
    ui->chatContent->setAttribute(Qt::WA_StyledBackground, true);
    ui->scrollAreaWidgetContents->setAttribute(Qt::WA_StyledBackground, true);

    // Le viewport du QScrollArea n'existe pas dans le .ui : on lui donne donc
    // un objectName afin qu'il puisse être stylé par la feuille de style
    ui->scrollArea->viewport()->setObjectName("scrollAreaViewport");
    ui->scrollArea->viewport()->setAttribute(Qt::WA_StyledBackground, true);
    ui->scrollArea->viewport()->setAutoFillBackground(false);

    // Reapplique la feuille de style locale maintenant que tous les objectName
    // nécessaires existent réellement
    this->setStyleSheet(this->styleSheet());

    // Apparait sous sa forme compacte
    ui->chatContent->setVisible(false);
    this->setMinimumHeight(COLLAPSED_HEIGHT);
    this->setMaximumHeight(COLLAPSED_HEIGHT);

    // Animation de déroulage
    m_animation = new QPropertyAnimation(this, "minimumHeight");
    m_animation->setDuration(250);
    m_animation->setEasingCurve(QEasingCurve::OutCubic);

    // Repositionne la fenetre a chaque animation
    connect(m_animation, &QPropertyAnimation::valueChanged, this, [this](){
        // On synchronise les deux contraintes
        this->setMaximumHeight(this->minimumHeight()); 
        
        if (this->window()) {
            QResizeEvent e(this->window()->size(), this->window()->size());
            QApplication::sendEvent(this->window(), &e);
        }
    });

    // Connexions
    connect(ui->toggleButton, &QPushButton::clicked, this, &ChatBox::onToggleButtonClicked);
    connect(ui->btnSend, &QPushButton::clicked, this, &ChatBox::onSendClicked);
    connect(ui->messageInput, &QLineEdit::returnPressed, this, &ChatBox::onSendClicked);
}

ChatBox::~ChatBox() { delete ui; }

void ChatBox::onToggleButtonClicked() {
    m_animation->stop();
    // On part toujours de la hauteur actuelle pour éviter les sauts visuels
    m_animation->setStartValue(this->height());

    if (m_expanded) { // Fermeture
        m_animation->setEndValue(COLLAPSED_HEIGHT);
        ui->chatContent->setVisible(false);
        ui->toggleButton->setText("▲ Chat");
    } else { // Ouverture
        ui->chatContent->setVisible(true);
        m_animation->setEndValue(EXPANDED_HEIGHT);
        ui->toggleButton->setText("▼ Chat");
    }

    m_animation->start();
    m_expanded = !m_expanded;
}

void ChatBox::onSendClicked() {
    QString text = ui->messageInput->text().trimmed();
    if (text.isEmpty()) return;

    emit messageSent(text);
    // Vide l'espace d'écriture apres envoi du message
    ui->messageInput->clear();
}

void ChatBox::addMessage(const QString &user, const QString &text,QString timePrefix) {
    const QString safeUser = user.toHtmlEscaped();
    const QString safeText = text.toHtmlEscaped();

    QLabel *msgLabel = new QLabel(
        QString("<span style=\"color: #888;\">[%1]</span> "
                "<span style=\"color: white;\"><b>%2:</b> %3</span>")
            .arg(timePrefix, safeUser, safeText),
        ui->scrollAreaWidgetContents
    );
    msgLabel->setWordWrap(true);
    msgLabel->setTextFormat(Qt::RichText);
    msgLabel->setProperty("chatMessage", true);

    ui->messagesLayout->insertWidget(ui->messagesLayout->count() - 1, msgLabel);

    // Scroll automatiquement au bas de la fenetre (peut etre a changer jsp)
    QTimer::singleShot(10, [this]() {
        ui->scrollArea->verticalScrollBar()->setValue(ui->scrollArea->verticalScrollBar()->maximum());
    });
}

void ChatBox::addNotification(const QString &text, QString timePrefix) {
    const QString safeText = text.toHtmlEscaped();

    QLabel *msgLabel = new QLabel(
        QString("<span style=\"color: #888;\">[%1]</span> "
                "<span style=\"color: #aaa;\"><i>%2</i></span>")
            .arg(timePrefix, safeText),
        ui->scrollAreaWidgetContents
    );

    msgLabel->setWordWrap(true);
    msgLabel->setTextFormat(Qt::RichText);
    msgLabel->setProperty("chatNotification", true);

    ui->messagesLayout->insertWidget(ui->messagesLayout->count() - 1, msgLabel);

    QTimer::singleShot(10, [this]() {
        ui->scrollArea->verticalScrollBar()->setValue(ui->scrollArea->verticalScrollBar()->maximum());
    });
}

void ChatBox::clearMessages() {
    while (ui->messagesLayout->count() > 1) {
        QLayoutItem* item = ui->messagesLayout->takeAt(0);
        if (item->widget()) {
            delete item->widget();
        }
        delete item;
    }
}