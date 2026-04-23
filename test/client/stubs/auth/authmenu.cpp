#include "auth/authmenu.h"

AuthMenu::AuthMenu(QWidget* parent)
    : QMainWindow(parent)
{
}

void AuthMenu::reconnectToSelectedServer()
{
    m_reconnectWasRequested = true;
}

bool AuthMenu::reconnectWasRequested() const
{
    return m_reconnectWasRequested;
}
