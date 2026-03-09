#ifndef SPRITE_LOADER_H
#define SPRITE_LOADER_H

#include <QPixmap>
#include <filesystem>

class sprite_loader
{
public:
    sprite_loader();
    void add_sprite();

private :
    QVector<QImage> sprites_loaded;

    std::vector<std::string> retrieve_from_path(std::string path);
    void load_from_path(std::string path);

};

#endif // SPRITE_LOADER_H
