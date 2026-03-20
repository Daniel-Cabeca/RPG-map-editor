#ifndef SPRITE_WINDOW_H
#define SPRITE_WINDOW_H

#include <QDockWidget>
#include <QListView>
#include <QModelIndex>
#include <QStandardItemModel>
#include <QVector>

class QImage;

class sprite_window : public QDockWidget
{
    Q_OBJECT
public:
    explicit sprite_window(QWidget *parent = nullptr);

    void add_sprite(const QImage &image);
    void clear_sprites();
    void setSpriteSelected(int index, bool selected);
    void setSelectedSprites(const QVector<int>& indices);
    bool isSpriteSelected(int index) const;

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

private :
    QListView *listView;
    QStandardItemModel *model;
    QVector<int> m_selectionBeforePress;
    QModelIndex m_pressedIndex;
signals:
    void spriteToggled(int index, bool selected);
    void spriteDoubleClicked(int index);
    void addSpriteRequested();
};

#endif // SPRITE_WINDOW_H
