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

private :
    QVector<QImage> sprites_loaded;

    std::vector<std::string> retrieve_from_path(std::string path);
    void load_from_path(std::string path);
    void copyTo(const QString &source, const QString &destination);
};

#endif // SPRITE_LOADER_H
