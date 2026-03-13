#ifndef SPRITE_WINDOW_H
#define SPRITE_WINDOW_H

#include <QDockWidget>
#include <QListView>
#include <QStandardItemModel>

class sprite_window : public QDockWidget
{
    Q_OBJECT
public:
    explicit sprite_window(QWidget *parent = nullptr);

    void add_sprite(const QImage &image);
    void clear_sprites();

private :
    QListView *listView;
    QStandardItemModel *model;
signals:
    void spriteSelected(int index);
};

#endif // SPRITE_WINDOW_H
