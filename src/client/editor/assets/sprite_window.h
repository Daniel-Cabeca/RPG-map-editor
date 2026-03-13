#ifndef SPRITE_WINDOW_H
#define SPRITE_WINDOW_H

#include <QWidget>
#include <QScrollArea>
#include <QGridLayout>

class sprite_window
{
    Q_OBJECT
public:
    sprite_window();
private :
    QScrollArea *m_scrollArea;
    QGridLayout *m_gridLayout;
    QWidget *m_container;
};

#endif // SPRITE_WINDOW_H
