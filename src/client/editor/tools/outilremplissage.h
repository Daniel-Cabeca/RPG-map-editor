#ifndef OUTILREMPLISSAGE_H
#define OUTILREMPLISSAGE_H

#include "outil.h"
class outilremplissage : public outil
{
public:
    outilremplissage();

    void appliquer(const QPoint &point, Layer& currentLayer) override;
    virtual ~outilremplissage() = default;
    float getTailleCurseur() const override {return -1;}
    void setTailleCurseur(float newTailleCurseur) override {return;}

    void updateTailleCurseur(float add_to) override {return;}
    QColor getCouleur() const;
    void setCouleur(const QColor &newCouleur);

private :
    QColor couleur = Qt::white;
};

#endif // OUTILREMPLISSAGE_H
