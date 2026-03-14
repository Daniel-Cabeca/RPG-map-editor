#ifndef OUTIL_H
#define OUTIL_H

#include <QPoint>
#include <QImage>

#include "editor/layers/couche.h"

class outil
{
public:
    outil();
    virtual void appliquer(const QPoint &point, Couche& couche_actuelle) = 0; // méthode abstract (donc implementer seulement dans les classes filles)

    virtual ~outil() {} //va supprimer outil en même temps que son enfant
    virtual float getTailleCurseur() const = 0; // méthode abstract
    virtual void setTailleCurseur(float newTailleCurseur) = 0; // méthode abstract

    void setDernierePosition(const QPoint &newDernierePosition) { derniere_position = newDernierePosition; }
    virtual void updateTailleCurseur(float add_to) = 0;
protected:
    float taille_curseur;
    QPoint derniere_position;
};

#endif // OUTIL_H

