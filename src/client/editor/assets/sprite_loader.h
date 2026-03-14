#ifndef SPRITE_LOADER_H
#define SPRITE_LOADER_H

#include <QPixmap>
#include <filesystem>
#include <QFileDialog>

class sprite_loader
{
public:
    sprite_loader();
    void addSprite();

    const QImage select_sprite(int new_sprite_id);
    const QImage get_selectedSprite();

    float getEspacement() const;
    void setEspacement(int pourcentage);

private :
    QVector<QImage> sprites_loaded;
    int selected_index;

    std::vector<std::string> retrieve_from_path(std::string path);
    void load_from_path(std::string path);
    void copyTo(const QString &source, const QString &destination);

    float espacement_objets = 1.0f;
};

#endif // SPRITE_LOADER_H
