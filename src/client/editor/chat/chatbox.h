#ifndef CHATBOX_H
#define CHATBOX_H

#include <QWidget>
#include <QPropertyAnimation>

namespace Ui { class ChatBox; }

class ChatBox : public QWidget {
    Q_OBJECT

public:
    explicit ChatBox(QWidget *parent = nullptr);
    ~ChatBox();

    // Call this when the server receives a new message to display it
    void addMessage(const QString &user, const QString &text,QString timePrefix);
    void addNotification(const QString &text, QString timePrefix);
    void clearMessages();
signals:
    // This is triggered when the user clicks 'Send' or presses Enter
    void messageSent(const QString &text);

private slots:
    void onToggleButtonClicked();
    void onSendClicked();

private:
    Ui::ChatBox *ui;
    bool m_expanded = false;
    QPropertyAnimation *m_animation;

    const int COLLAPSED_HEIGHT = 35;
    const int EXPANDED_HEIGHT = 350;
};

#endif // CHATBOX_H