#ifndef TEST_CLIENT_STUBS_AUTH_AUTHMENU_H
#define TEST_CLIENT_STUBS_AUTH_AUTHMENU_H

#include <QMainWindow>

class AuthMenu : public QMainWindow
{
    Q_OBJECT

public:
    explicit AuthMenu(QWidget* parent = nullptr);

    void reconnectToSelectedServer();
    bool reconnectWasRequested() const;

private:
    bool m_reconnectWasRequested = false;
};

#endif // TEST_CLIENT_STUBS_AUTH_AUTHMENU_H
