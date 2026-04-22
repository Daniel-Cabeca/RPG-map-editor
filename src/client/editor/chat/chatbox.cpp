#include "chatbox.h"
#include "ui_chatbox.h"
#include <QLabel>
#include <QTimer>
#include <QScrollBar>
#include <QResizeEvent>
#include <QApplication>
ChatBox::ChatBox(QWidget *parent) : QWidget(parent), ui(new Ui::ChatBox) {
    ui->setupUi(this);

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

void ChatBox::addMessage(const QString &user, const QString &text) {
    QLabel *msgLabel = new QLabel(QString("<b>%1:</b> %2").arg(user, text), this);
    msgLabel->setWordWrap(true);
    msgLabel->setStyleSheet("color: white; margin-bottom: 5px;");

    ui->messagesLayout->insertWidget(ui->messagesLayout->count() - 1, msgLabel);

    // Scroll automatiquement au bas de la fenetre (peut etre a changer jsp)
    QTimer::singleShot(10, [this]() {
        ui->scrollArea->verticalScrollBar()->setValue(ui->scrollArea->verticalScrollBar()->maximum());
    });
}