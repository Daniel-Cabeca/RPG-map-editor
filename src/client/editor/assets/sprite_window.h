#ifndef SPRITE_WINDOW_H
#define SPRITE_WINDOW_H

#include <QDockWidget>
#include <QListView>
#include <QStandardItemModel>

class QImage;

class sprite_window : public QDockWidget
{
    Q_OBJECT
public:
    explicit sprite_window(QWidget *parent = nullptr);

    void add_sprite(const QImage &image);
    void clear_sprites();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

private :
    QListView *listView;
    QStandardItemModel *model;
signals:
    void spriteSelected(int index);
    void spriteDoubleClicked(int index);
    void addSpriteRequested();
};

#endif // SPRITE_WINDOW_H
