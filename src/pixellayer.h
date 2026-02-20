#ifndef PIXELLAYER_H
#define PIXELLAYER_H

#include <QString>
#include <QImage>

class PixelLayer{
private:
    int id;
    QString name;
    bool visible;
    QImage image;

public:
    PixelLayer(int id_,const QString& name_, int w, int h);
    int getId() const { return id; }
    bool isVisible() const { return visible; }
    void setVisible(bool v) { visible = v; }

    QImage& getImage() { return image; }
    QString getName() const { return name; }
};



#endif // PIXELLAYER_H
