#include "networkmanager.h"


QWebSocket* NetworkManager::ws() const
{
    return m_ws;
}

void NetworkManager::setWs( QWebSocket* newWs)
{
    m_ws = newWs;
}
