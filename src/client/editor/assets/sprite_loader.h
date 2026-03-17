#ifndef SPRITE_LOADER_H
#define SPRITE_LOADER_H

#include <QImage>
#include <QVector>
#include <QFileDialog>
#include <QString>
#include <filesystem>

class sprite_loader
{
public:
    sprite_loader();
    void addSprite();

    const QImage select_sprite(int new_sprite_id);
    void clear_selection();
    const QImage get_selectedSprite() const;
    QImage getSprite(int index) const;
    const QVector<QImage>& getSprites() const;
    int getSelectedIndex() const { return selected_index; }

    float getEspacement() const;
    void setEspacement(int pourcentage);

private:
    QVector<QImage> sprites_loaded;
    int selected_index = -1;

    std::vector<std::string> retrieve_from_path(const std::string& path) const;
    void load_from_path(const std::string& path);
    void copyTo(const QString &source, const QString &destination);

    float espacement_objets = 1.0f;
};

#endif // SPRITE_LOADER_H
